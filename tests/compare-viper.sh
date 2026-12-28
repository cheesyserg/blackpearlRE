#!/bin/bash
set -e
root=$PWD
d=$(mktemp -d)
mkdir -p "$d/effects" "$d/utils"
cp viper-ref/{AnalogX,ViPERBass,DiffSurround}.{h,cpp} "$d/effects"
cp viper-ref/{FIR,Polyphase,WaveBuffer,Harmonic,Biquad,MultiBiquad,Subwoofer}.{cpp,h} "$d/utils"
echo "#define VIPER_DEFAULT_SAMPLING_RATE 44100" > "$d/constants.h"
gcc -Os -fno-strict-aliasing -DVIPER_COMPARE -c firmware/target/viper.c -o "$d/v.o"
cd "$d"
g++ -std=c++17 -O2 -I. "$root/tests/viper_compare.cpp" effects/*.cpp utils/*.cpp v.o -o compare
./compare
