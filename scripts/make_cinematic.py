#!/usr/bin/env python3
"""Assemble an AeroCommand showcase video from genuine captured application frames.

Every frame comes from `ground-control --capture-frames` (with `frames.csv`). Frames are placed on the
timeline by their recorded capture timestamps (variable durations, scaled to simulation pace), then converted to a constant
30 FPS stream by repeating frames; nothing is interpolated or generated. Editing is limited to cuts,
short cross-fades between segments, and text captions.

Usage:
  make_cinematic.py storyboard.json output.mp4 --ffmpeg PATH [--width 1920] [--crf 20] [--report out.json]

storyboard.json:
  {"segments": [{"capture": "DIR", "start": 6.0, "end": 14.0, "caption": "text", "title": "optional big title",
                 "subtitle": "...", "state": "Live|Stale (optional)", "skip": 0.0, "take": 5.0,
                 "capture_speed": 1.0}],
   "fade": 0.5}
  start/end select by simulation time; skip/take trim by capture wall time inside that selection.
"""
from __future__ import annotations

import argparse
import csv
import json
import subprocess
import sys
import tempfile
from pathlib import Path

FONT = "C\\:/Windows/Fonts/segoeui.ttf"
FONT_BOLD = "C\\:/Windows/Fonts/segoeuib.ttf"


def load_rows(capture: Path) -> list[dict]:
    with open(capture / "frames.csv", newline="", encoding="utf-8") as handle:
        rows = list(csv.DictReader(handle))
    for row in rows:
        row["sim"] = float(row["sim_time_s"])
        row["wall"] = float(row["wall_ms"]) / 1000.0
    # Encoders finish out of order; wall_ms (render-synchronisation time) is the true frame order.
    rows.sort(key=lambda r: r["wall"])
    return rows


def text_file(tmp: Path, name: str, text: str) -> str:
    path = tmp / name
    path.write_text(text, encoding="utf-8")
    return str(path).replace("\\", "/").replace(":", "\\:")


def build_segment(ffmpeg: str, seg: dict, index: int, tmp: Path, width: int, crf: int,
                  fps: int, root: Path | None) -> tuple[Path, dict]:
    capture = root / seg["capture"] if root else Path(seg["capture"])
    frames_dir = capture / "frames" if (capture / "frames").is_dir() else capture
    rows = [r for r in load_rows(frames_dir if (frames_dir / "frames.csv").exists() else capture)
            if seg["start"] <= r["sim"] <= seg["end"]
            and (not seg.get("state") or r["telemetry_state"] == seg["state"])]
    # Optional wall-clock trimming inside the selection (needed for Stale, where sim time is frozen).
    if rows and ("skip" in seg or "take" in seg):
        first = rows[0]["wall"] + float(seg.get("skip", 0.0))
        last = first + float(seg.get("take", 1e9))
        rows = [r for r in rows if first <= r["wall"] <= last]
    if len(rows) < 2:
        raise SystemExit(f"segment {index}: fewer than 2 frames in {seg['start']}-{seg['end']}")
    # Durations come from the real wall-clock gaps between captured frames, scaled by the simulator
    # speed used during capture, so playback follows simulation pace. Telemetry updates at 10 Hz, so
    # several frames legitimately share one sim_time_s value.
    capture_speed = float(seg.get("capture_speed", 1.0))
    speed = float(seg.get("speed", 1.0))
    concat = tmp / f"seg{index}.txt"
    with open(concat, "w", encoding="utf-8") as out:
        for current, following in zip(rows, rows[1:]):
            duration = max(0.001, (following["wall"] - current["wall"]) * capture_speed / speed)
            path = (frames_dir / current["file"]).resolve().as_posix()
            out.write(f"file '{path}'\nduration {duration:.4f}\n")
        last = (frames_dir / rows[-1]["file"]).resolve().as_posix()
        out.write(f"file '{last}'\nduration {1.0 / fps:.4f}\nfile '{last}'\n")
    seconds = (rows[-1]["wall"] - rows[0]["wall"]) * capture_speed / speed + 1.0 / fps
    filters = [f"scale={width}:-2:flags=lanczos:in_range=pc:out_range=tv:out_color_matrix=bt709",
               f"fps={fps}"]
    scale = width / 1920
    if seg.get("title"):
        title = text_file(tmp, f"title{index}.txt", seg["title"])
        sub = text_file(tmp, f"sub{index}.txt", seg.get("subtitle", ""))
        alpha = "if(lt(t,0.5),t/0.5,if(gt(t,{e}),max(0,({d}-t)/0.6),1))".format(
            e=max(0.6, seconds - 0.6), d=seconds)
        filters.append(
            f"drawbox=x=0:y=ih*0.36:w=iw:h=ih*0.22:color=0x0b1118@0.78:t=fill:enable='lt(t,{seconds:.2f})'")
        filters.append(f"drawtext=fontfile='{FONT_BOLD}':textfile='{title}':fontcolor=white:fontsize={int(64*scale)}"
                       f":x=(w-tw)/2:y=h*0.40:alpha='{alpha}'")
        filters.append(f"drawtext=fontfile='{FONT}':textfile='{sub}':fontcolor=0xb48cf2:fontsize={int(30*scale)}"
                       f":x=(w-tw)/2:y=h*0.40+{int(86*scale)}:alpha='{alpha}'")
    if seg.get("caption"):
        cap = text_file(tmp, f"cap{index}.txt", seg["caption"])
        alpha = "if(lt(t,0.4),t/0.4,if(gt(t,{e}),max(0,({d}-t)/0.4),1))".format(
            e=max(0.5, seconds - 0.45), d=seconds)
        filters.append(f"drawtext=fontfile='{FONT}':textfile='{cap}':fontcolor=white:fontsize={int(32*scale)}"
                       f":box=1:boxcolor=0x0b1118@0.72:boxborderw={int(18*scale)}"
                       f":x={int(40*scale)}:y=h*0.655:alpha='{alpha}'")
    filters.append("format=yuv420p")
    out_path = tmp / f"seg{index}.mp4"
    cmd = [ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0",
           "-i", str(concat), "-vf", ",".join(filters), "-an", "-c:v", "libx264",
           "-profile:v", "high", "-preset", "slow", "-crf", str(crf), "-color_range", "tv",
           "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
           "-r", str(fps), str(out_path)]
    subprocess.run(cmd, check=True)
    stats = {"index": index, "capture": seg["capture"], "sim_start": rows[0]["sim"],
             "sim_end": rows[-1]["sim"], "unique_frames": len(rows), "seconds": round(seconds, 3),
             "unique_fps": round(len(rows) / max(seconds, 1e-6), 2), "speed": speed,
             "capture_speed": capture_speed,
             "caption": seg.get("caption", ""), "title": seg.get("title", ""),
             "state_filter": seg.get("state", ""),
             "telemetry_states": sorted({r["telemetry_state"] for r in rows}),
             "camera_modes": sorted({r["camera_mode"] for r in rows}),
             "inset_modes": sorted({r["inset_mode"] for r in rows})}
    return out_path, stats


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("storyboard", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--ffmpeg", required=True)
    parser.add_argument("--width", type=int, default=1920)
    parser.add_argument("--crf", type=int, default=20)
    parser.add_argument("--fps", type=int, default=30)
    parser.add_argument("--report", type=Path)
    parser.add_argument("--capture-root", type=Path, help="base directory for relative segment captures")
    args = parser.parse_args()
    board = json.loads(args.storyboard.read_text(encoding="utf-8"))
    fade = float(board.get("fade", 0.5))
    with tempfile.TemporaryDirectory() as tmpdir:
        tmp = Path(tmpdir)
        parts, stats = [], []
        for i, seg in enumerate(board["segments"]):
            path, info = build_segment(args.ffmpeg, seg, i, tmp, args.width, args.crf, args.fps,
                                       args.capture_root)
            parts.append(path)
            stats.append(info)
        inputs: list[str] = []
        for part in parts:
            inputs += ["-i", str(part)]
        graph, offset, last = [], 0.0, "[0:v]"
        for i in range(1, len(parts)):
            offset += stats[i - 1]["seconds"] - fade
            label = f"[x{i}]"
            graph.append(f"{last}[{i}:v]xfade=transition=fade:duration={fade}:offset={offset:.3f}{label}")
            last = label
        args.output.parent.mkdir(parents=True, exist_ok=True)
        cmd = [args.ffmpeg, "-hide_banner", "-loglevel", "error", "-y", *inputs]
        if graph:
            cmd += ["-filter_complex", ";".join(graph), "-map", last]
        cmd += ["-an", "-c:v", "libx264", "-profile:v", "high", "-preset", "slow", "-crf", str(args.crf),
                "-pix_fmt", "yuv420p", "-color_range", "tv", "-colorspace", "bt709",
                "-color_primaries", "bt709", "-color_trc", "bt709", "-r", str(args.fps),
                "-metadata", "title=AeroCommand UAV ground-control simulator (simulation only)",
                "-metadata", "comment=Genuine application captures; synthetic data; cuts, fades and captions only",
                "-movflags", "+faststart", str(args.output)]
        subprocess.run(cmd, check=True)
    total = sum(s["seconds"] for s in stats) - fade * (len(stats) - 1)
    report = {"output": str(args.output), "bytes": args.output.stat().st_size, "width": args.width,
              "encoded_fps": args.fps, "duration_s": round(total, 2),
              "unique_frames": sum(s["unique_frames"] for s in stats), "segments": stats,
              "note": "Frames repeated to reach the encoded FPS; no interpolation or generated imagery."}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps({k: report[k] for k in ("output", "bytes", "duration_s", "unique_frames")}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
