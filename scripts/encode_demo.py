#!/usr/bin/env python3
"""Encode AeroCommand captured application frames into README-friendly previews.

Input: a directory of frames written by `ground-control --capture-frames DIR` (frame-00000.jpg ...).
Output: an animated WebP (and optionally GIF) using Pillow, plus an MP4 if an `ffmpeg`
executable is available on PATH. No network access; no third-party media.
"""
from __future__ import annotations

import argparse
import csv
import statistics
import tempfile
import shutil
import subprocess
import sys
from pathlib import Path



def frame_timeline(directory: Path, source_fps: float) -> tuple[list[Path], list[float]]:
    """Prefer actual readback wall timestamps; CSV workers may finish out of order."""
    manifest = directory / "frames.csv"
    if manifest.exists():
        with manifest.open(newline="", encoding="utf-8") as stream:
            rows = sorted(csv.DictReader(stream), key=lambda row: int(row["wall_ms"]))
        if not rows:
            raise ValueError("capture manifest has no saved frames")
        paths = []
        times = []
        for row in rows:
            name = row["file"]
            if Path(name).name != name or not name.startswith("frame-") or not name.endswith(".jpg"):
                raise ValueError("invalid frame filename in manifest")
            path = directory / name
            if not path.is_file():
                raise ValueError(f"manifest frame is missing: {path}")
            paths.append(path)
            times.append(int(row["wall_ms"]) / 1000.0)
        intervals = [b - a for a, b in zip(times, times[1:])]
        if any(interval <= 0 for interval in intervals):
            raise ValueError("capture wall timestamps must be distinct and increasing")
        return paths, intervals + [statistics.median(intervals) if intervals else 1 / source_fps]
    paths = sorted(directory.glob("frame-*.jpg"))
    if not paths:
        raise ValueError(f"no frames in {directory}")
    return paths, [1 / source_fps] * len(paths)


def load_frames(paths: list[Path], width: int, step: int) -> list:
    from PIL import Image
    frames = []
    for path in paths[::step]:
        with Image.open(path) as image:
            image = image.convert("RGB")
            if image.width != width:
                height = round(image.height * width / image.width)
                image = image.resize((width, height), Image.LANCZOS)
            frames.append(image.copy())
    return frames


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path)
    parser.add_argument("output_stem", type=Path, help="e.g. docs/demo/aerocommand-demo")
    parser.add_argument("--source-fps", type=float, default=10.0)
    parser.add_argument("--step", type=int, default=2, help="use every Nth frame for previews")
    parser.add_argument("--width", type=int, default=960)
    parser.add_argument("--gif", action="store_true")
    parser.add_argument("--quality", type=int, default=60)
    parser.add_argument("--no-webp", action="store_true", help="skip the animated WebP preview")
    parser.add_argument("--ffmpeg", type=Path, help="ffmpeg executable (default: ffmpeg on PATH)")
    parser.add_argument("--mp4-width", type=int, default=1280, help="0 keeps the capture width")
    parser.add_argument("--mp4-fps", type=int, default=30,
                        help="output rate; captured frames are repeated, never interpolated")
    parser.add_argument("--crf", type=int, default=26)
    args = parser.parse_args()

    if args.source_fps <= 0 or args.step < 1:
        parser.error("source FPS and step must be positive")
    try:
        paths, durations = frame_timeline(args.frames, args.source_fps)
    except ValueError as error:
        parser.error(str(error))
    preview_durations = [max(1, round(1000 * sum(durations[i:i + args.step])))
                         for i in range(0, len(paths), args.step)]
    print("Timeline: " + ("frames.csv wall_ms" if (args.frames / "frames.csv").exists()
                          else "legacy constant source FPS"))
    args.output_stem.parent.mkdir(parents=True, exist_ok=True)
    if not args.no_webp:
        frames = load_frames(paths, args.width, args.step)
        duration_ms = preview_durations
        webp = args.output_stem.with_suffix(".webp")
        frames[0].save(webp, save_all=True, append_images=frames[1:], duration=duration_ms,
                       loop=0, quality=args.quality, method=4)
        print(f"WEBP {webp} frames={len(frames)} bytes={webp.stat().st_size}")

    if args.gif:
        from PIL import Image
        frames = load_frames(paths, args.width, args.step)
        duration_ms = preview_durations
        gif = args.output_stem.with_suffix(".gif")
        palette = [f.quantize(colors=128, method=Image.Quantize.MEDIANCUT) for f in frames]
        palette[0].save(gif, save_all=True, append_images=palette[1:], duration=duration_ms, loop=0,
                        optimize=True)
        print(f"GIF {gif} bytes={gif.stat().st_size}")

    ffmpeg = str(args.ffmpeg) if args.ffmpeg else shutil.which("ffmpeg")
    if not ffmpeg:
        print("MP4 NOT RUN: ffmpeg not found on PATH")
        return 0
    mp4 = args.output_stem.with_suffix(".mp4")
    # JPEG frames are full-range BT.601; convert to limited-range BT.709 yuv420p for broad player
    # compatibility. The fps filter repeats captured frames; it never interpolates new ones.
    width = args.mp4_width if args.mp4_width else "iw"
    filters = [f"scale={width}:-2:flags=lanczos:in_range=pc:out_range=tv:out_color_matrix=bt709",
               f"fps={args.mp4_fps}", "format=yuv420p"]
    cmd = [ffmpeg, "-hide_banner", "-loglevel", "error", "-y",
           "-f", "concat", "-safe", "0", "-i", "TIMELINE_FILE",
           "-vf", ",".join(filters), "-an", "-c:v", "libx264", "-profile:v", "high",
           "-color_range", "tv", "-colorspace", "bt709", "-color_primaries", "bt709",
           "-color_trc", "bt709", "-crf", str(args.crf), "-preset", "slow",
           "-metadata", "title=AeroCommand synthetic flight demo (simulation only)",
           "-metadata", "comment=Genuine application capture; synthetic data; not real flight",
           "-movflags", "+faststart", "-t", f"{sum(durations):.9f}", str(mp4)]
    # The concat demuxer carries real per-frame durations, including capture-window gaps.
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", suffix=".ffconcat",
                                     delete=False, dir=args.output_stem.parent) as timeline:
        timeline.write("ffconcat version 1.0\n")
        def file_line(path: Path) -> str:
            escaped = path.resolve().as_posix().replace("'", "'\\''")
            return f"file '{escaped}'\noption framerate 1000\n"
        for path, duration in zip(paths, durations):
            timeline.write(file_line(path))
            timeline.write(f"duration {duration:.9f}\n")
        timeline.write(file_line(paths[-1]))
    cmd[cmd.index("TIMELINE_FILE")] = timeline.name
    try:
        subprocess.run(cmd, check=True)
    finally:
        Path(timeline.name).unlink(missing_ok=True)
    print(f"MP4 {mp4} bytes={mp4.stat().st_size}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
