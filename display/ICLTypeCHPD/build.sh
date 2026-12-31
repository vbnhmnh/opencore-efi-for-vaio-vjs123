#!/bin/sh
# usage: build.sh <Lilu.kext/Contents/Resources> <MacKernelSDK>
set -e
cd "$(dirname "$0")"
L=$1; SDK=/Library/Developer/CommandLineTools/SDKs/MacOSX14.4.sdk; M=$2; K=$M/Headers
F="-arch x86_64 -mmacosx-version-min=10.6 -isysroot $SDK -mkernel -nostdinc -fno-builtin -fno-common -Os -fvisibility=hidden -fstack-protector-strong -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -DPRODUCT_NAME=ICLTypeCHPD -DMODULE_VERSION=1.3.0 -DLILU_KEXTPATCH_SUPPORT -I$K"
rm -rf build; mkdir -p build ICLTypeCHPD.kext/Contents/MacOS
CXX="-std=c++17 -fapple-kext -fno-rtti -fno-exceptions -fno-asynchronous-unwind-tables -w -Wno-inconsistent-missing-override -Wno-deprecated-declarations"
clang++ $F $CXX "-I$L" -c kern_start.cpp -o build/a.o &
clang++ $F $CXX "-I$L" -c "$L/Library/plugin_start.cpp" -o build/b.o &
clang $F -c kmod_info.c -o build/c.o &
wait
clang++ -arch x86_64 -mmacosx-version-min=10.6 -isysroot $SDK -nostdlib -Xlinker -kext -Xlinker -no_data_const -L"$M/Library/x86_64" build/a.o build/b.o build/c.o -lkmod -o ICLTypeCHPD.kext/Contents/MacOS/ICLTypeCHPD
cp Info.plist ICLTypeCHPD.kext/Contents/
