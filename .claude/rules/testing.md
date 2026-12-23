---
paths:
  - "src/vanillapdf.unittest/**"
- "src/vanillapdf.faulttest/**"
  - "src/vanillapdf.test/**"
  - "src/vanillapdf.benchmark/**"
---

# Testing

## Test Organization

- Unit tests in `src/vanillapdf.unittest/`
- Fault injection tests in `src/vanillapdf.faulttest/` (only with `VANILLAPDF_ENABLE_FAULT_INJECTION`; run with `ctest -L fault_injection`; a sweep of any PDF: `vanillapdf.faulttest --gtest_filter=CorpusSweep.* --document=<pdf>`)
- Integration tests in `src/vanillapdf.test/`
- Benchmarks in `src/vanillapdf.benchmark/`

## Test Fixtures

- New PDF fixtures go into the external [vanillapdf-testdata](https://github.com/vanillapdf/vanillapdf-testdata) corpus, not into `fixtures/` of this repository. The `fixtures/` folder has grown once already and must not grow again.
  1. Add the file to `corpus/custom/` of vanillapdf-testdata, with its entry in `manifest.json` (a `note` that says why it exists, and `skip` for the stages it cannot pass).
  2. Cut a new release of vanillapdf-testdata and bump the URL and hashes in `cmake/testdata.cmake`.
  3. Check the behavior with a `vanillapdf.tools` subcommand and a ctest in `src/vanillapdf.tools/CMakeLists.txt` that reads `${VANILLAPDF_CORPUS_DIR}`. The corpus run of `vanillapdf.test` covers every `valid` fixture automatically.
- Keep the generator of a synthetic fixture with the fixture in vanillapdf-testdata, not in `scripts/` of this repository.
- Add a file to `fixtures/` only when the corpus cannot work, and say why in `fixtures/README.md`. Examples: a unit test that compiles the file into a header (unit tests never read the corpus), or a non-ASCII file name that the archive extraction breaks.
- An expected failure (a file that the library must refuse to read in full, because it breaks the specification or exceeds a vanillapdf limit) never goes into the corpus, and the manifest gets no field for it: the expected error code (`VANILLAPDF_ERROR_PARSE_EXCEPTION`) and message belong to vanillapdf, not to the testdata. Every corpus document must be `valid`, and the corpus run reads it. Put it into `fixtures/`, its generator into `scripts/`, and check it with a `vanillapdf.tools` ctest that reads `${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/`.
- An expected failure in a tool test matches the error that the library logs (`PASS_REGULAR_EXPRESSION`), not the exit code: a crash also fails, and the log line names the cause.
- The tools never `assert` on a failed library call (`RETURN_ERROR_IF_NOT_SUCCESS` prints it and returns `VANILLAPDF_TOOLS_ERROR_FAILURE`). An `assert` marks a programming error; a malformed input file is not one. An abort would also fail an expected-failure test in Debug on Linux and macOS, where ctest counts a signal as a failure whatever the output.

## Running Tests

`VANILLAPDF_ENABLE_TESTS` defaults to OFF (package/consumer builds get the library alone); every CMake preset sets it ON, as it does `VANILLAPDF_ENABLE_TOOLS`. Run:
```bash
ctest --preset windows-x64-msvc-18
```

Run specific test suites:
```bash
ctest --preset windows-x64-msvc-18 -R "unittest"     # Unit tests only
ctest --preset windows-x64-msvc-18 -R "test"         # Integration tests only
ctest --preset windows-x64-msvc-18 -R "benchmark"    # Benchmarks only
```

Run individual test cases with verbose output:
```bash
ctest --preset windows-x64-msvc-18 -R "objects_test" --verbose
ctest --preset windows-x64-msvc-18 -R "signature_verifier_test" --output-on-failure
```

**Windows (Visual Studio) specific**: Visual Studio is a multi-config generator, so you must specify build configuration:
```bash
# Specify configuration with --build-config
ctest --preset windows-x64-msvc-18 --build-config Debug -R "SignatureVerifier" --output-on-failure
ctest --preset windows-x64-msvc-18 --build-config Release -R "unittest"
```

## Code Coverage

Enable code coverage (GCC/Clang only):
```bash
cmake --preset linux-x64-gcc -DVANILLAPDF_ENABLE_COVERAGE=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build --preset linux-x64-gcc
ctest --preset linux-x64-gcc
gcovr -r . --xml-pretty -o coverage.xml  # Generate coverage report
```

Coverage reports are automatically generated in CI and uploaded to Codecov.

## Sanitizers

Available sanitizers (Linux/macOS GCC/Clang only, Debug builds):
```bash
cmake --preset linux-x64-gcc -DVANILLAPDF_ENABLE_ASAN=ON -DCMAKE_BUILD_TYPE=Debug
cmake --preset linux-x64-gcc -DVANILLAPDF_ENABLE_UBSAN=ON -DCMAKE_BUILD_TYPE=Debug
cmake --preset linux-x64-gcc -DVANILLAPDF_ENABLE_TSAN=ON -DCMAKE_BUILD_TYPE=Debug
```

Note: ASan and TSan are mutually exclusive and cannot be enabled simultaneously.

## Performance Improvement Workflow

Every performance change must be justified with benchmark data:

1. **Add benchmark** — write a Google Benchmark test covering the hot path before making changes
2. **Measure baseline** — build and run in Release mode, record results
3. **Commit baseline** — commit the benchmark with baseline results in a comment
4. **Implement the change**
5. **Measure impact** — run the same benchmark in Release mode, record new results
6. **Commit with comparison** — include both before/after results in the benchmark comment
