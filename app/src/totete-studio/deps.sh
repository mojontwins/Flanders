#!/bin/sh
# TOTETE Studio: build FLTK 1.4.1 (static) into ./deps, for Linux and, with
# llvm-mingw, for Windows. Then:
#   cmake -S . -B build -DFLTK_DIR=$PWD/deps/linux/share/fltk && cmake --build build
#   cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=$PWD/deps/mingw.cmake \
#         -DFLTK_DIR=$PWD/deps/win/CMake && cmake --build build-win
# Linux needs the X11, Xrender, fontconfig and freetype headers; Xft too
# (libxft-dev) for good fonts. Without it, set XFT_SRC to libXft's sources
# and they're compiled here (that's how the prebuilt binary was made).
# MINGW: llvm-mingw's folder (for Windows; skipped if unset).
# On Windows itself (an MSYS2 UCRT64 shell) it builds deps/win natively.
set -e
D="$(cd "$(dirname "$0")" && pwd)/deps"
mkdir -p "$D" && cd "$D"
[ -d fltk ] || git clone --depth 1 --branch release-1.4.1 https://github.com/fltk/fltk.git fltk
OPTS="-DCMAKE_BUILD_TYPE=Release -DFLTK_BUILD_TEST=OFF -DFLTK_BUILD_EXAMPLES=OFF -DFLTK_BUILD_FLUID=OFF \
 -DFLTK_BUILD_FLTK_OPTIONS=OFF -DFLTK_BUILD_GL=OFF -DFLTK_BUILD_SHARED_LIBS=OFF \
 -DFLTK_USE_SYSTEM_LIBPNG=OFF -DFLTK_USE_SYSTEM_ZLIB=OFF -DFLTK_USE_SYSTEM_LIBJPEG=OFF"

case "$(uname -s)" in
MINGW*|MSYS*|UCRT*|CLANG*)
	cmake -S fltk -B build-win -G "MSYS Makefiles" $OPTS -DCMAKE_INSTALL_PREFIX="$D/win"
	cmake --build build-win -j8 && cmake --install build-win
	echo "FLTK for Windows in $D/win. Then: cmake -S . -B build -G \"MSYS Makefiles\" -DFLTK_DIR=$D/win/CMake"
	exit 0;;
esac

XFT=""
if [ -n "$XFT_SRC" ]; then
	mkdir -p xft/lib xft/include/X11/Xft obj
	( cd "$XFT_SRC" && [ -f config.h ] || ./configure >/dev/null )
	for f in "$XFT_SRC"/src/*.c; do
		gcc -O2 -fPIC -DHAVE_CONFIG_H -I"$XFT_SRC" -I"$XFT_SRC/include" -I"$XFT_SRC/include/X11/Xft" \
			-I/usr/include/freetype2 -c "$f" -o obj/$(basename "$f" .c).o
	done
	ar rcs xft/lib/libXft.a obj/*.o
	cp "$XFT_SRC"/include/X11/Xft/Xft.h "$XFT_SRC"/include/X11/Xft/XftCompat.h xft/include/X11/Xft/
	XFT="-DFLTK_USE_XFT=ON -DX11_Xft_INCLUDE_PATH=$D/xft/include -DX11_Xft_LIB=$D/xft/lib/libXft.a"
	export CFLAGS="-I$D/xft/include -I/usr/include/freetype2" CXXFLAGS="-I$D/xft/include -I/usr/include/freetype2"
fi
cmake -S fltk -B build-linux $OPTS -DFLTK_BACKEND_WAYLAND=OFF -DFLTK_USE_PANGO=OFF -DFLTK_GRAPHICS_CAIRO=OFF \
	$XFT -DCMAKE_INSTALL_PREFIX="$D/linux"
cmake --build build-linux -j8 && cmake --install build-linux

if [ -n "$MINGW" ]; then
	cat > mingw.cmake <<EOT
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER $MINGW/bin/x86_64-w64-mingw32-clang)
set(CMAKE_CXX_COMPILER $MINGW/bin/x86_64-w64-mingw32-clang++)
set(CMAKE_RC_COMPILER $MINGW/bin/x86_64-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH $MINGW/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
EOT
	unset CFLAGS CXXFLAGS
	cmake -S fltk -B build-win -DCMAKE_TOOLCHAIN_FILE="$D/mingw.cmake" $OPTS -DCMAKE_INSTALL_PREFIX="$D/win"
	cmake --build build-win -j8 && cmake --install build-win
fi
