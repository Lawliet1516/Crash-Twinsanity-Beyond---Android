#!/bin/sh
# Compila libmain.so (o jogo) para Android arm64. Precisa do split (tools/split.py) feito com o seu disco e de android/deps.sh.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDK=${ANDROID_HOME:-$HOME/Android/Sdk}
NDK=$SDK/ndk/29.0.14206865
BIN=$SDK/cmake/3.31.6/bin
D=$ROOT/build/native/deps
export PS2DEV=${PS2DEV:-$D/ps2/ps2dev}
export PS2SDK=${PS2SDK:-$PS2DEV/ps2sdk}
OUT=$ROOT/build/native/android
[ -f "$OUT/build.ninja" ] || "$BIN/cmake" -S "$ROOT/native" -B "$OUT" -G Ninja -DCMAKE_MAKE_PROGRAM="$BIN/ninja" \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 \
  -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DTWIN_ANDROID_CLANG="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android28-clang++" \
  -DSDL3_DIR="$D/sdl3-android/lib/cmake/SDL3" -Dglslang_DIR="$D/glslang-android/lib/cmake/glslang" \
  -DCMAKE_FIND_ROOT_PATH="$D/sdl3-android;$D/glslang-android" \
  -DTWIN_FFMPEG_DIR="$D/ffmpeg-android" -DPython3_EXECUTABLE="$ROOT/.venv/bin/python"
"$BIN/cmake" --build "$OUT" -- -j${JOBS:-2} "$@"

# O APK
APK=$ROOT/build/native/apk
STRIP=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip
rm -rf "$APK"; mkdir -p "$APK/jniLibs/arm64-v8a" "$APK/assets/fonts"
for lib in "$OUT/libmain.so" "$D/sdl3-android/lib/libSDL3.so" "$D/ffmpeg-android/lib/libavcodec.so" "$D/ffmpeg-android/lib/libavutil.so"; do
  "$STRIP" --strip-unneeded -o "$APK/jniLibs/arm64-v8a/$(basename "$lib")" "$lib"
done
cp "$ROOT"/native/third_party/fonts/*.ttf "$ROOT"/native/third_party/fonts/*.txt "$APK/assets/fonts/"
cp "$ROOT/android/titulo/beyond.bin" "$APK/assets/"
cp -r "$ROOT/android/menu" "$ROOT/android/water" "$APK/assets/"
# (O mergulho tem dados do disco: feito nesta máquina, fora do repositório)
[ ! -d "$ROOT/android/mergulho" ] || cp -r "$ROOT/android/mergulho" "$APK/assets/"
# (The pier's port has textures of the player's disc: made on this machine, never in the repository; fase-baia/empacota_porto.py)
[ ! -d "$ROOT/android/porto" ] || cp -r "$ROOT/android/porto" "$APK/assets/"
# A voz do título, se houver (não vai no repositório)
[ ! -f "$ROOT/android/titulo/voz.wav" ] || cp "$ROOT/android/titulo/voz.wav" "$APK/assets/"
[ -n "${JAVA_HOME:-}" ] || for j in "$HOME"/tools/jdk-*; do [ -x "$j/bin/javac" ] && export JAVA_HOME="$j"; done
ANDROID_HOME=$SDK "$ROOT/android/gradlew" -p "$ROOT/android" assembleDebug -q
ls -lh "$ROOT/android/app/build/outputs/apk/debug/app-debug.apk"
