# Third-party software

The official desktop builds include the native [Velopack 1.2.161 SDK](licenses/velopack.txt)
and the managed distributions include its installer or updater. Velopack is MIT licensed.

The MIT license in LICENSE covers original ThickMarks software. Dependencies retain their own licenses. Release builds use unmodified, dynamically linked Qt 6.8.3. Open `QtSources-6.8.3.txt` alongside this file or on the [release page](https://github.com/vincentlaucsb/ThickMarks/releases) for direct source downloads, backup links and SHA-256 checksums. The [Qt 6.8.3 backup](https://github.com/vincentlaucsb/ThickMarks/releases/tag/v2026.12.20.1) contains the same archives as Qt. The QtNotices.txt file collects the source package license texts and attribution metadata. These archives also include files for optional components that ThickMarks does not use.

ThickMarks uses shared Qt libraries under LGPL v3. Qt is copyright The Qt Company Ltd and other contributors. The runtime uses Qt Core, GUI, QML, Quick, Quick Controls (Basic), Layouts, Dialogs, SVG and their platform and support plugins. Qt Test is used during development. No commercial license is required for this configuration. The LGPL and incorporated GPL terms are in the licenses directory. Users may replace the shared libraries with compatible builds and debug modifications by reverse engineering.

For redistribution, include the corresponding Qt source for the actual binaries (including patches and build scripts) or provide a compliant offer and access. Match the installed version against the [Qt source archive](https://download.qt.io/archive/qt/). Preserve the ability to relink, replace and run modified libraries. Audit the actual package against [Qt's licensing guidance](https://www.qt.io/development/open-source-lgpl-obligations) and [third-party notices](https://doc.qt.io/qt-6/licenses-used-in-qt.html). Include notices for bundled third-party code, redistributables and platform dependencies from the exact kit. See [release packaging](https://github.com/vincentlaucsb/ThickMarks/blob/master/docs/releases.md) for reproducible steps.

The Linux Qt kit includes ICU 73.2. Its [Unicode and third-party notices](licenses/ICU-73.2.txt) are installed with the license files. On Windows the Microsoft Visual C++ runtime and Direct3D support files are provided under their own Microsoft redistribution terms.

Boost.Multiprecision and Boost headers use the Boost Software License 1.0, included here. Copyright belongs to their respective contributors. Catch2 v3 is a test-only dependency (BSL-1.0 and BSD-3-Clause). Refer to vcpkg's installed share/catch2/copyright for its bundled notices. CMake (BSD-3-Clause), Ninja (Apache-2.0), vcpkg (MIT) and compiler tools are build dependencies.

The core uses [Glaze 9.1.0](licenses/glaze.txt) from the vcpkg baseline, [miniz 3.1.2](licenses/miniz.txt) and [csv-parser 508bd863](licenses/csv-parser.txt), all MIT. The latter two use hash-checked CMake downloads. CSV threading and SIMD are off for portability. Networking and reflection modules are unnecessary in normal builds.

The optional Windows Sketch prototype adds [Excalidraw 0.18.1](licenses/excalidraw.txt)
and React / React DOM 18.3.1 (MIT). See [font notices](licenses/sketch-fonts.txt)
and the generated SketchNotices.txt installed beside this document for bundled
npm packages. Node, npm, TypeScript and esbuild run at build time. Windows Ink
is supplied by the operating system. The optional shared Qt WebEngine,
WebChannel, Positioning and Concurrent modules use the Qt kit's licenses.
See [Qt WebEngine licensing and Chromium notices](https://doc.qt.io/qt-6.8/qtwebengine-licensing.html).
Before public redistribution, extend the release source archive and attribution
audit to cover these additional Qt modules, Chromium and the exact font files.
