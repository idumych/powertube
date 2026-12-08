#!/bin/sh
# build-deps.sh — cross-builds what PowerTube's Renku arm64 package needs and Renku's arm64
# repositories lack: QuickJS-ng's qjs, the JavaScript engine yt-dlp runs YouTube's challenge
# solver in. It's linked statically and goes in the package next to the app.
# (From the beos-app-platforms template, which builds zlib and OpenSSL instead.)
#
#   sh tools/haiku-arm64/make-sysroot.sh ~/.cache/haiku-arm64    (once)
#   . ~/.cache/haiku-arm64/env.sh
#   sh tools/haiku-arm64/build-deps.sh
#   make HAIKU_CROSS=1    (Makefile: -I$(HAIKU_ARM64)/deps/include -L$(HAIKU_ARM64)/deps/lib)
#
# Use the versions, checksums and Haiku patches of HaikuPorts' x86_64 packages (their
# recipes and patchsets are fetched from haikuports/haikuports). Installs into
# $HAIKU_ARM64/deps. Example of a larger library built this way: TDLib (Powergram's
# tools/haiku-arm64/build-deps.sh), which first generates its sources with a native build.
set -eu
[ -n "${HAIKU_ARM64:-}" ] || { echo "build-deps: source env.sh from make-sysroot.sh first" >&2; exit 1; }
W=$HAIKU_ARM64
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$W/src; B=$W/build; DEPS=$W/deps
JOBS=$(nproc 2>/dev/null || echo 4)
export TMPDIR=${TMPDIR:-$W/tmp}; mkdir -p "$TMPDIR" "$SRC/recipes" "$B" "$DEPS"
TARGET=aarch64-unknown-haiku
HP=https://raw.githubusercontent.com/haikuports/haikuports/master
say() { printf '\n== %s\n' "$*"; }

fetch() {   # url file sha256
	[ -s "$SRC/$2" ] || curl -fsSL -o "$SRC/$2" "$1"
	echo "$3  $SRC/$2" | sha256sum -c --quiet
}
patchset() {   # path in haikuports, e.g. dev-libs/openssl/patches/openssl3-3.5.9.patchset
	[ -s "$SRC/recipes/${1##*/}" ] || curl -fsSL -o "$SRC/recipes/${1##*/}" "$HP/$1"
}
unpack() {  # archive dir [patchset]
	rm -rf "$B/$2"; mkdir -p "$B/$2"
	tar xf "$SRC/$1" -C "$B/$2" --strip-components=1
	[ -z "${3:-}" ] || ( cd "$B/$2" && patch -p1 -s < "$SRC/recipes/$3" )
}
CFLAGS_X="$HAIKU_CROSS_CFLAGS -O2 -fPIC"
LDFLAGS_X="$HAIKU_CROSS_LDFLAGS"

# A CMake toolchain file for the app's own CMake libraries
cat > "$B/haiku-arm64.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Haiku)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER $(command -v "$CC"))
set(CMAKE_CXX_COMPILER $(command -v "$CXX"))
set(CMAKE_SYSROOT $HAIKU_ARM64_SYSROOT)
set(CMAKE_C_FLAGS_INIT "$HAIKU_CROSS_CFLAGS")
set(CMAKE_CXX_FLAGS_INIT "$HAIKU_CROSS_CFLAGS")
set(CMAKE_EXE_LINKER_FLAGS_INIT "$HAIKU_CROSS_LDFLAGS -lnetwork")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "$HAIKU_CROSS_LDFLAGS -lnetwork")
set(CMAKE_FIND_ROOT_PATH $DEPS $HAIKU_ARM64_SYSROOT $HAIKU_ARM64_SYSROOT/develop)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
EOF
cmake_lib() {   # dir [cmake options...]
	d=$1; shift
	( cd "$B/$d" && cmake -B build-arm64 -S . -DCMAKE_TOOLCHAIN_FILE="$B/haiku-arm64.cmake" \
		-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$DEPS" -DBUILD_SHARED_LIBS=OFF \
		-DOPENSSL_ROOT_DIR="$DEPS" -DOPENSSL_USE_STATIC_LIBS=TRUE \
		-DZLIB_ROOT="$DEPS" -DZLIB_USE_STATIC_LIBS=ON "$@" > "$B/$d-cmake.log" 2>&1 \
		&& cmake --build build-arm64 -j"$JOBS" > "$B/$d-build.log" 2>&1 \
		&& cmake --install build-arm64 > /dev/null ) \
		|| { tail -30 "$B/$d-cmake.log" "$B/$d-build.log" 2>/dev/null; exit 1; }
}
autotools_lib() {   # dir [configure options...]
	d=$1; shift
	( cd "$B/$d" && ./configure --host=$TARGET --prefix="$DEPS" --disable-shared \
		CC=$CC CXX=$CXX CFLAGS="$CFLAGS_X" CXXFLAGS="$CFLAGS_X" LDFLAGS="$LDFLAGS_X" "$@" \
		> "$B/$d-configure.log" 2>&1 && make -j"$JOBS" install > "$B/$d-build.log" 2>&1 ) \
		|| { tail -30 "$B/$d-configure.log" "$B/$d-build.log" 2>/dev/null; exit 1; }
}

say quickjs-ng
# HaikuPorts' version and checksum (dev-lang/quickjs-ng/quickjs_ng-0.17.0.recipe; no patches)
fetch https://github.com/quickjs-ng/quickjs/archive/refs/tags/v0.17.0.tar.gz quickjs-ng.tar.gz \
	559bc4c420475e55c7ab4510adbc562f55d7524d75e8e89d79ce4bb02f5687d9
unpack quickjs-ng.tar.gz quickjs-ng
cmake_lib quickjs-ng -DQJS_BUILD_LIBC=ON
file "$DEPS/bin/qjs"
