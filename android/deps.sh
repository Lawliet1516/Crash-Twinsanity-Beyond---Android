#!/bin/sh
# SDL3, glslang e FFmpeg para Android arm64, nas versões que o native/tools/build_linux.py usa.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDK=${ANDROID_HOME:-$HOME/Android/Sdk}
NDK=$SDK/ndk/29.0.14206865
CMAKE=$SDK/cmake/3.31.6/bin/cmake
NINJA=$SDK/cmake/3.31.6/bin/ninja
API=28
DEPS=$ROOT/build/native/deps
TC=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
mkdir -p "$DEPS"; cd "$DEPS"

fetch() { [ -f "$2" ] || { curl -fsSL -o "$2.part" "$1"; mv "$2.part" "$2"; }; echo "$3  $2" | sha256sum -c -; }
sha() { sed -n "s/^$1 = \"\(.*\)\"/\1/p" "$ROOT/native/tools/build_linux.py"; }
SDLV=$(sha SDL_VERSION); GLV=$(sha GLSLANG_VERSION)
fetch "https://github.com/libsdl-org/SDL/releases/download/release-$SDLV/SDL3-$SDLV.tar.gz" "SDL3-$SDLV.tar.gz" "$(sha SDL_SHA256)"
fetch "https://github.com/KhronosGroup/glslang/archive/refs/tags/$GLV.tar.gz" "glslang-$GLV.tar.gz" "$(sha GLSLANG_SHA256)"
[ -d "SDL3-$SDLV" ] || tar -xf "SDL3-$SDLV.tar.gz"
[ -d "glslang-$GLV" ] || tar -xf "glslang-$GLV.tar.gz"

build() { # fonte nome opções...
  src=$1; name=$2; shift 2
  [ -f "$name/.done" ] && return
  "$CMAKE" -S "$src" -B "$name-build" -G Ninja -DCMAKE_MAKE_PROGRAM="$NINJA" \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-$API -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$DEPS/$name" \
    -DCMAKE_INSTALL_LIBDIR=lib "$@"
  "$CMAKE" --build "$name-build" -j2 --target install
  touch "$name/.done"
}
build "SDL3-$SDLV" sdl3-android -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_STATIC=OFF -DSDL_SHARED=ON
build "glslang-$GLV" glslang-android -DBUILD_SHARED_LIBS=OFF -DENABLE_OPT=OFF -DENABLE_HLSL=OFF \
  -DENABLE_GLSLANG_BINARIES=OFF -DGLSLANG_TESTS=OFF -DBUILD_EXTERNAL=OFF -DENABLE_SPVREMAPPER=OFF

# FFmpeg: a mesma configuração do native/tools/build_ffmpeg.sh (só o decodificador de MPEG-2, LGPL)
FFV=$(sed -n 's/^VERSION=//p' "$ROOT/native/tools/build_ffmpeg.sh")
if [ ! -f ffmpeg-android/.done ]; then
  fetch "https://ffmpeg.org/releases/ffmpeg-$FFV.tar.xz" "ffmpeg-$FFV.tar.xz" "$(sed -n 's/^SHA256=//p' "$ROOT/native/tools/build_ffmpeg.sh")"
  [ -d "ffmpeg-$FFV" ] || tar -xf "ffmpeg-$FFV.tar.xz"
  mkdir -p ffmpeg-android-build; cd ffmpeg-android-build
  "../ffmpeg-$FFV/configure" --prefix="$DEPS/ffmpeg-android" --disable-everything \
    --disable-gpl --disable-nonfree --disable-version3 --disable-programs --disable-doc --disable-network \
    --disable-autodetect --disable-avdevice --disable-avformat --disable-avfilter --disable-swresample \
    --disable-swscale --enable-decoder=mpeg2video --enable-parser=mpegvideo --enable-shared --disable-static \
    --enable-pic --enable-pthreads --enable-cross-compile --target-os=android --arch=aarch64 \
    --cc="$TC/aarch64-linux-android$API-clang" --nm="$TC/llvm-nm" --ar="$TC/llvm-ar" \
    --ranlib="$TC/llvm-ranlib" --strip="$TC/llvm-strip"
  make -j2 && make install
  touch "$DEPS/ffmpeg-android/.done"
fi
echo "DEPENDENCIAS OK"
