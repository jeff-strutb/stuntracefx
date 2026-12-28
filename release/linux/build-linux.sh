#!/bin/sh
# build-linux.sh: the Linux game for x86_64 and arm64, run on a Linux machine
# by release/build.sh (over ssh, in the folder it sends).
#
#   WORK/src/        the source at the commit built: native/, release/
#   WORK/nshvc/      nativeshvc, at its commit
#   WORK/vk/         Vulkan's headers (vulkan/, vk_video/)
#   WORK/sysroot-*   Ubuntu 22.04's C library per CPU (sysroot.py makes them once)
#
# Out: WORK/out-ARCH/{stuntracefx, shaders/, icon.png, icon.argb}.
# Needs gcc, gcc-aarch64-linux-gnu, cmake, ninja, python3, glslangValidator and
# spirv-cross on the machine.
#
# Usage: build-linux.sh WORK
set -e
WORK=$(cd "$1" && pwd)
LINUX=$WORK/src/release/linux
for A in amd64 arm64; do
    [ -d "$WORK/sysroot-$A" ] || python3 "$LINUX/sysroot.py" $A "$WORK/sysroot-$A"
done
for A in amd64 arm64; do
    if [ $A = arm64 ]; then T=aarch64-linux-gnu-; M=aarch64-linux-gnu; else T=; M=x86_64-linux-gnu; fi
    SYS=$WORK/sysroot-$A
    # gcc searches its own folders before the sysroot's: the build machine's C
    # library (its libm.so; a cross gcc's /usr/aarch64-linux-gnu, headers too),
    # which can be far newer than 2.35. Only gcc's own headers, then the
    # sysroot's; the sysroot's start files and libraries first. The build's own
    # folder is not named in what is built.
    CFLAGS="-nostdinc -isystem $(${T}gcc -print-file-name=include) -isystem $SYS/usr/include/$M -isystem $SYS/usr/include -ffile-prefix-map=$WORK/="
    LDFLAGS="-B$SYS/usr/lib/$M/ -L$SYS/lib/$M -L$SYS/usr/lib/$M"
    D=$WORK/game-$A
    O=$WORK/out-$A
    rm -rf "$D" "$O"
    mkdir -p "$O"
    if ! { cmake -S "$WORK/src/native/stuntracefx" -B "$D" -G Ninja -DCMAKE_BUILD_TYPE=Release \
               -DCMAKE_TOOLCHAIN_FILE="$LINUX/toolchain.cmake" -DSRFX_ARCH=$A -DSRFX_SYSROOT="$SYS" \
               -DSRFX_CFLAGS="$CFLAGS" -DSRFX_LDFLAGS="$LDFLAGS" \
               -DNSHVC_ROOT="$WORK/nshvc" -DNSHVC_HOST=linux -DNSHVC_RENDER=vulkan -DNSHVC_VULKAN_INCLUDE="$WORK/vk" &&
           cmake --build "$D"; } > "$D.log" 2>&1; then
        grep -E "error|Error" "$D.log" | head -20
        echo "build-linux.sh: the game did not build for $A ($D.log)" >&2
        exit 1
    fi
    ${T}strip -o "$O/stuntracefx" "$D/stuntracefx"
    cp -R "$D/shaders" "$O/shaders"
    cp "$D/icon.png" "$D/icon.argb" "$O/"
    # the newest glibc it needs: 2.35 or older, so Linux from 2022 on runs it
    v=$(${T}objdump -T "$O/stuntracefx" | grep -o 'GLIBC_2\.[0-9]*' | cut -d. -f2 | sort -n | tail -1)
    echo "linux-$A needs glibc 2.$v"
    if [ "$v" -gt 35 ]; then echo "build-linux.sh: the game needs glibc 2.$v, newer than 2.35" >&2; exit 1; fi
done
