# Runtime components

CarryPlus dynamically loads replaceable Qt libraries. The application does not restrict replacement or debugging of modified libraries. See LICENSE and licenses/ for notices.

- [Qt Base 6.12.1](https://code.qt.io/cgit/qt/qtbase.git/tree/?h=v6.12.1) by The Qt Company and contributors. Core, GUI, Widgets, Concurrent and qwindows. LGPL v3. [Source archive](https://download.qt.io/archive/qt/6.12/6.12.1/submodules/qtbase-everywhere-src-6.12.1.tar.xz).
- [GCC 15.1](https://gcc.gnu.org/pub/gcc/releases/gcc-15.1.0/) runtime libgcc and libstdc++ under GPL v3 with GCC Runtime Library Exception. [MinGW-w64](https://www.mingw-w64.org/) winpthreads terms are included.
- [python-zstandard 0.26.0](https://pypi.org/project/zstandard/0.26.0/) and [Zstandard](https://github.com/facebook/zstd) under their BSD licenses.
- Windows releases include selected files from CPython 3.12.9 x64 (see runtime/LICENSE.txt) and its Visual C++ runtime dependencies. The game icon with ED badge belongs to the respective rights holders and is excluded from the project license. Game names and identifiers belong to their respective owners.
