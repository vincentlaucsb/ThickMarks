# Quality checks

The [Build and test workflow](../.github/workflows/build.yml) runs on pushes and pull requests. Release packaging requires the desktop matrix, core tests, coverage generation, sanitizer and fuzz checks, formatting, and release script tests. Use the [build guide](build.md) to prepare Qt and vcpkg.

## Optional CSV tests on Windows

Add an expression and its exact formatted result to [calculations.csv](../tests/csv/calculations.csv). The next CTest run reads the edited file directly. Quote fields containing commas and double any embedded quote, as in the inch example.

The `csv-mingw` preset builds the C++23 engine and a separate C++26 Catch2 executable. It uses MinGW-w64 GCC 16 with `-freflection`, Ninja, CMake and vcpkg. The tested versions were GCC 16.2, Ninja 1.13.2 and CMake 4.3.2. Put the MinGW bin directory first on PATH for both building and testing and set VCPKG_ROOT as in the [build guide](build.md).

The preset expects a [csv-parser checkout](https://github.com/vincentlaucsb/csv-parser) with the [reader module](https://github.com/vincentlaucsb/csv-parser/pull/371) at `../csv-parser`. Override it by adding `-DTHICKMARKS_CSV_SOURCE_DIR=C:/path/to/csv-parser` to the configure command.

```powershell
cmake --preset csv-mingw
cmake --build --preset csv-mingw
ctest --preset csv-mingw
```

Run `ctest --preset csv-mingw -R '^csv$'` to check only the CSV cases. Catch2 runs the calculation assertions once per record. The test links `csv::reader_module` and imports `csv.reader`, which keeps DataFrame and writing code out of the build. Reflection matches the first row's `expression` and `expected` headers to the members of `Calculation` in either order. Duplicate headers, inconsistent row widths and files without calculations fail the test.

## Coverage

Linux Debug instruments production C++ using GCC. Catch2 exercises the engine and Qt Test drives the desktop. The CI report includes core and app/src, excluding tests, generated files, dependencies and QML. QML behavior is checked by the desktop tests. An empty report fails CI.

Download the cpp-coverage artifact and open index.html. The XML is also sent to [Codecov](https://app.codecov.io/gh/vincentlaucsb/ThickMarks) for pushes and same-repository pull requests. Enable this repository in Codecov for dashboards. A separate job uses [GitHub OIDC](https://github.com/codecov/codecov-action#using-oidc) so no long-lived upload token is needed. A Codecov outage does not block publishing. Fork pull requests retain GitHub artifacts without requesting upload credentials.

Reproduce in a fresh GCC build tree with gcovr 8.9 installed in a Python virtual environment.

```sh
cmake --preset debug -B build/coverage-debug -DCMAKE_CXX_FLAGS=--coverage
cmake --build build/coverage-debug
ctest --test-dir build/coverage-debug --output-on-failure --no-tests=error
mkdir -p build/coverage
gcovr build/coverage-debug --root . --filter '^core/' --filter '^app/src/' \
  --cobertura build/coverage/coverage.xml --html-details build/coverage/index.html \
  --print-summary --fail-under-line 1
```

Use a fresh build directory for a new baseline. GCC otherwise merges execution counters across runs.

## Windows coverage

For a local measurement with Visual Studio's native coverage tools, open a developer PowerShell with the Qt and vcpkg environment from the build guide. Install Visual Studio Code Coverage if the console is unavailable.

```powershell
cmake --preset debug
cmake --build --preset debug
$cov = "$env:VSINSTALLDIR\Common7\IDE\Extensions\Microsoft\CodeCoverage.Console\Microsoft.CodeCoverage.Console.exe"
& $cov collect --settings scripts/coverage-windows.xml -f cobertura -o build/coverage-local.xml ctest --preset debug
```

This reports instrumented production C++ lines linked into the test executables. It excludes the application entry point and QML. The Windows tool counts instrumented lines per binary and may count shared engine code more than once. Its results are separate from the GCC measurement uploaded in CI.

## Sanitizers and fuzzing

On Windows use a Visual Studio developer shell with the AddressSanitizer component and run the sanitize preset for MSVC AddressSanitizer. Run the sanitize preset on Linux to exercise the core under ASan and UBSan. The sanitizer job also builds a separate Clang 19 and libstdc++ fuzzer using installed Boost headers. It runs for 60 seconds with read-only seeds from tests/corpus and a writable build/corpus. Inputs are limited to 4096 bytes. The fuzzer exercises parsing, arithmetic, measurement formatting, incremental edits and Markdown export.

Download the fuzz-reproducers artifact after a failure and replay with `build/fuzz/thickmarks_fuzz path/to/input`. Add a small regression test for the failure and retain useful inputs as corpus seeds. See the [build guide](build.md) for local build commands.
