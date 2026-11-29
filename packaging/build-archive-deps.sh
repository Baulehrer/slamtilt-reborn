#!/bin/sh
# Builds zlib, liblzma (xz) and libarchive as small static libraries for the
# original-media import (ZIP, 7z, RAR, LHA). Same recipe on every platform.
#   build-archive-deps.sh CONTEXT_DIR WORK_DIR PREFIX [CMAKE_TOOLCHAIN_FILE]
# CONTEXT_DIR holds the pinned tarballs listed in packaging/compat-sources.json.
# Emscripten: run inside emcmake by setting SLAM_CMAKE="emcmake cmake".
set -eu
context=$1; work=$2; prefix=$3; toolchain=${4:-}
cmake_cmd=${SLAM_CMAKE:-cmake}
jobs=${SLAM_COMPAT_JOBS:-3}
check() { echo "$2  $context/$1" | sha256sum -c - >/dev/null || { echo "Checksum mismatch: $1" >&2; exit 1; }; }
check zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
check xz-5.6.3.tar.gz b1d45295d3f71f25a4c9101bd7c8d16cb56348bbef3bbc738da0351e17c73317
check libarchive-3.8.10.tar.gz a1bffbe5152cfe869751179e7b16648c87c461cb8c46eee75062efbe164cc57c
mkdir -p "$work" "$prefix"
for t in zlib-1.3.1 xz-5.6.3 libarchive-3.8.10; do
  [ -d "$work/$t" ] || tar -xzf "$context/$t.tar.gz" -C "$work"
done
tc=""
[ -n "$toolchain" ] && tc="-DCMAKE_TOOLCHAIN_FILE=$toolchain"
common="-DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$prefix -DCMAKE_PREFIX_PATH=$prefix -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF"
$cmake_cmd -S "$work/zlib-1.3.1" -B "$work/zlib-build" $tc $common -DZLIB_BUILD_EXAMPLES=OFF
cmake --build "$work/zlib-build" -j "$jobs" --target zlibstatic
mkdir -p "$prefix/lib" "$prefix/include"
cp "$work/zlib-1.3.1/zlib.h" "$work/zlib-build/zconf.h" "$prefix/include/"
cp "$(find "$work/zlib-build" -maxdepth 1 \( -name 'libz.a' -o -name 'libzlibstatic.a' -o -name 'zlibstatic.lib' -o -name 'libzs.a' \) | head -1)" "$prefix/lib/libz.a"
$cmake_cmd -S "$work/xz-5.6.3" -B "$work/xz-build" $tc $common -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF \
  -DXZ_TOOL_LZMADEC=OFF -DXZ_TOOL_LZMAINFO=OFF -DXZ_TOOL_SCRIPTS=OFF -DXZ_TOOL_SYMLINKS=OFF \
  -DXZ_NLS=OFF -DXZ_DOC=OFF -DXZ_THREADS=no -DXZ_ENCODERS= -DXZ_SANDBOX=no
cmake --build "$work/xz-build" -j "$jobs"
cmake --install "$work/xz-build"
$cmake_cmd -S "$work/libarchive-3.8.10" -B "$work/libarchive-build" $tc $common \
  -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF -DENABLE_TEST=OFF \
  -DENABLE_ACL=OFF -DENABLE_XATTR=OFF -DENABLE_ICONV=OFF -DENABLE_LIBXML2=OFF -DENABLE_EXPAT=OFF \
  -DENABLE_OPENSSL=OFF -DENABLE_MBEDTLS=OFF -DENABLE_NETTLE=OFF -DENABLE_CNG=OFF -DENABLE_LIBB2=OFF \
  -DENABLE_LZ4=OFF -DENABLE_ZSTD=OFF -DENABLE_BZip2=OFF -DENABLE_LZO=OFF -DENABLE_PCREPOSIX=OFF \
  -DENABLE_PCRE2POSIX=OFF -DENABLE_WERROR=OFF -DENABLE_INSTALL=ON \
  -DENABLE_ZLIB=ON -DENABLE_LZMA=ON -DZLIB_ROOT="$prefix" -DZLIB_LIBRARY="$prefix/lib/libz.a" -DZLIB_INCLUDE_DIR="$prefix/include" -DLIBLZMA_ROOT="$prefix"
cmake --build "$work/libarchive-build" -j "$jobs" --target archive_static
cp "$work/libarchive-3.8.10/libarchive/archive.h" "$work/libarchive-3.8.10/libarchive/archive_entry.h" "$prefix/include/"
cp "$(find "$work/libarchive-build" -name 'libarchive*.a' | head -1)" "$prefix/lib/libarchive.a"
mkdir -p "$prefix/share/licenses"
cp "$work/libarchive-3.8.10/COPYING" "$prefix/share/licenses/libarchive.txt"
cp "$work/xz-5.6.3/COPYING" "$prefix/share/licenses/xz.txt"
cp "$work/zlib-1.3.1/LICENSE" "$prefix/share/licenses/zlib.txt"
echo "Archive libraries ready in $prefix"
