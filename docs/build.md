# Build and deployment

Use a recent compiler and standard library with C++23 std::expected. Recommended configurations are Visual Studio 2022 17.10+ or newer with Desktop development with C++, GCC 13+ on Ubuntu 24.04, and Apple Clang from Xcode 16+ on macOS. Use matching compiler and Qt kit architectures. CMake 3.25+, Git, Ninja and a shared desktop Qt 6.8+ are required for the app. Install Qt Base, Declarative (QML, Quick, Controls, Dialogs, Layouts), SVG, tools, shader tools and translations. Qt Test comes with Base. For Linux install the Qt platform plugin prerequisites, including libxcb-cursor0, OpenGL, XKB and fontconfig. A graphical session is needed for interactive use.

The presets use vcpkg manifest mode for Boost.Multiprecision, Glaze and Catch2. CMake FetchContent downloads pinned miniz and csv-parser archives. For an offline rebuild set FETCHCONTENT_SOURCE_DIR_MINIZ and FETCHCONTENT_SOURCE_DIR_CSV_PARSER to matching unpacked sources. The optional csv-mingw preset uses its sibling csv-parser checkout instead. Use a full checkout with the baseline history. Cloning and the initial dependency build require network access. Running ThickMarks does not.

## Windows

From a Visual Studio x64 developer PowerShell, adapting the paths to your installations, run

```powershell
git clone https://github.com/microsoft/vcpkg.git C:/dev/vcpkg
$env:VCPKG_ROOT = "C:/dev/vcpkg"
& "$env:VCPKG_ROOT/bootstrap-vcpkg.bat" -disableMetrics
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
$env:Path = "$env:CMAKE_PREFIX_PATH/bin;$env:Path"
cmake --preset release
cmake --build --preset release
ctest --preset release
cmake --install build/release --prefix "$PWD/build/stage"
./build/stage/bin/ThickMarks.exe
```

Qt deployment invokes windeployqt. Keep bin, plugins, qml, translations, share and qt.conf together. Install the matching Visual C++ redistributable on the destination machine if needed.

### Keep a local Windows installation up to date

Set `THICKMARKS_DEV=1` and run `cmake --build --preset release` to install or refresh ThickMarks for your Windows account. The default Release build deploys the app and its runtime to `%LOCALAPPDATA%\Programs\ThickMarks` and registers a Start menu shortcut and an entry in **Settings → Apps → Installed apps**. No administrator access is needed. Close the installed app before rebuilding. If it is open, the update waits until the next build after you close it.

The build reads the process environment first and falls back to the Windows user variable if absent. Set `$env:THICKMARKS_DEV = '0'` to skip installation in one shell. Debug, core-only and CI builds skip installation. To remove the app permanently, disable the variable and uninstall ThickMarks from Installed apps. Keep your documents outside the installation directory. Extra files there block updates and removal to protect your work.

## Linux and macOS

Install Ninja, zip, unzip, curl, tar and the compiler toolchain. On macOS select Xcode and install its command line tools. From the repository root, run

```sh
git clone https://github.com/microsoft/vcpkg.git "$HOME/vcpkg"
export VCPKG_ROOT="$HOME/vcpkg"
"$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics
export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"  # macOS uses macos in place of gcc_64
export PATH="$CMAKE_PREFIX_PATH/bin:$PATH"
cmake --preset release
cmake --build --preset release
ctest --preset release
cmake --install build/release --prefix "$PWD/build/stage"
```

On Linux run build/stage/bin/ThickMarks. Keep the full tree including libraries, QML imports, platform plugins and notices. Package on the oldest target distribution and verify system dependencies on a clean desktop. On macOS use `open build/stage/ThickMarks.app`. Qt's deployment step uses macdeployqt on the bundle. Sign and notarize separately for public distribution.

The install prefix must be absolute. [Qt's QML deployment script](https://doc.qt.io/qt-6/qt-generate-deploy-qml-app-script.html) scans imports and deploys runtime dependencies. Check the stage on a clean target without development environment paths. Audit licenses and ship corresponding Qt sources or a compliant offer before distributing. See [notices](THIRD_PARTY.md).

## Other builds

For deterministic captures, offline comparisons and approval of individual Linux images from Windows, see the [visual review workflow](visual.md).

All four presets support configure, build and test with the same preset name. debug and release build the app and tests. core is optimized and has no Qt requirement. sanitize builds only the core and tests in Debug with AddressSanitizer and UndefinedBehaviorSanitizer on GCC or Clang. MSVC supports AddressSanitizer only. Install the C++ AddressSanitizer component in Visual Studio. The build disables incompatible runtime checks and container annotations to match prebuilt libraries. Use separate build directories when changing compilers. The desktop test uses Qt's offscreen platform and software renderer. If offscreen Windows runs lack fonts, set QT_QPA_FONTDIR to a local directory of TrueType fonts. Set THICKMARKS_SHOT to an absolute PNG path to save test-window captures.

```sh
cmake --preset core -DTHICKMARKS_BENCHMARKS=ON
cmake --build --preset core
ctest --preset core
./build/core/thickmarks_benchmarks
```

The benchmark reports arithmetic means in microseconds after a warm-up. The 1,000-line workload changes the first assignment every time and includes downstream evaluation but excludes rendering. Measure optimized builds on a quiet machine. The engineering targets are under 100 µs per typical expression, under 250 ms from cold process launch to first paint, under 75 MB idle memory where practical, negligible idle CPU and smooth resize and editing. Track working set, CPU and frame timing separately on each native desktop. These are targets, not guarantees.

For fuzzing, use upstream Clang with compiler-rt/libFuzzer and a standard library providing std::expected such as libstdc++ 13 with Clang 19. Use the same standard library as the installed libFuzzer runtime. Use a fresh configuration and a writable corpus directory.

```sh
CC=clang-19 CXX=clang++-19 cmake --preset sanitize -B build/fuzz -DTHICKMARKS_FUZZ=ON
cmake --build build/fuzz --target thickmarks_fuzz
mkdir -p build/corpus
./build/fuzz/thickmarks_fuzz -max_len=4096 -max_total_time=60 build/corpus
```

## Embedding the desktop

A parent CMake project can set THICKMARKS_APP_ENTRY to an absolute C++ entry
point before add_subdirectory. Keep the default entry point for standalone builds.
The host sets its application identity before constructing Pad, provides the pad
and files context properties and loads ThickMarks.Main. Optional initial properties
productName, aboutText and extraSettingsLabel customize the shell. Connect the
extraSettingsRequested signal to open a host dialog.

Documents exposes the current native projectPath and raw SHA-256 projectRevision.
An optional synchronous projectWriter receives the destination and validated
archive bytes for Save and Autosave. Return false to use the normal atomic writer,
return true only after atomically storing those exact bytes, or throw a standard
exception to report failure. Recovery, templates and text exports stay separate.
