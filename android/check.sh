#!/bin/bash
# Confere quais arquivos do jogo e da plataforma compilam para Android arm64 (não precisa do disco).
ROOT=$(cd "$(dirname "$0")/.." && pwd); cd "$ROOT"
TC=$HOME/Android/Sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/linux-x86_64/bin
D=build/native/deps
OUT=build/native/check; mkdir -p $OUT; : > $OUT/erros.log; : > $OUT/falhas.txt
files=$(ls src/game/*.cpp src/debug.cpp src/gcc2.cpp src/main.cpp; grep '^src/' native/reused_ps2.txt | sed 's/[[:space:]]*#.*//'; find src/platform/native -name '*.cpp')
n=0
for f in $files; do
  n=$((n+1))
  $TC/aarch64-linux-android28-clang++ -fsyntax-only -std=gnu++2c -fno-exceptions -fno-rtti -fno-threadsafe-statics \
    -fno-strict-aliasing -fwrapv -ffp-contract=off -w -DTWIN_NATIVE -DTWIN_VULKAN=1 -Iandroid/shim -Inative/include -Iinclude \
    -Isrc/platform/native -I$D/sdl3-android/include -I$D/ffmpeg-android/include -I$D/glslang-android/include $f \
    > $OUT/um.log 2>&1 || { echo $f >> $OUT/falhas.txt; grep -m3 'error' $OUT/um.log >> $OUT/erros.log; }
done
echo "$n arquivos, $(wc -l < $OUT/falhas.txt) com erro"
