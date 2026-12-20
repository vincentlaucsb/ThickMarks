# Contributing

Start with the [build guide](docs/build.md) and [quality checks](docs/quality.md). Run the core preset for math work and debug or release for desktop changes. Keep Qt out of core and register new units in core/src/units.cpp. Preserve exact values until presentation. Include a failing example and regression test for fixes. Update the language guide for syntax changes.

Format C++ with clang-format 19.1.7 and the repository style. Use four spaces for QML. Run CTest, including offscreen UI tests for desktop changes. Check keyboard navigation, both themes, narrow windows and non-integer display scaling for visual changes. Avoid committing generated builds, credentials or personal documents. Contributions to original code are under the MIT license.
