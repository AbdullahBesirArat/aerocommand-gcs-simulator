# Testing

From the repository root, use the `dev` preset with CMake, Ninja, and a matching Qt and compiler kit. Set `CMAKE_PREFIX_PATH` to your Qt kit and put the kit’s runtime binaries and compiler on `PATH`.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

See the [build setup](README.md#build-and-test) for offline dependency options and the [test report](docs/testing/TEST_REPORT.md) for verified results and quality-gate commands.
