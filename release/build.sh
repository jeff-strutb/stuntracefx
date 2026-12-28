#!/bin/sh
# release/build.sh: build the downloads: the finished game for each system, with none of the cartridge's data in it. The
# player's ROM is asked for on the first launch (native/setup). Runs on a Mac.
#
#   release/build.sh [macos] [windows] [linux] [ios] [android]      (none named: all)
#
#   build/release/dist/
#     StuntRaceFX-VERSION-macOS.zip             Stunt Race FX.app, universal, signed and notarized
#     StuntRaceFX-VERSION-Windows.zip           a folder with Stunt Race FX.exe, x64
#     StuntRaceFX-VERSION-Linux-x86_64.tar.gz   a folder with the program Stunt Race FX
#     StuntRaceFX-VERSION-Linux-arm64.tar.gz
#     StuntRaceFX-VERSION-iOS.ipa               for iPhone and iPad, unsigned: the player signs it
#     StuntRaceFX-VERSION-Android-arm64.apk     signed with the key given
#     StuntRaceFX-VERSION-Android-x86_64.apk
#     REV                                       the commit they are all from (empty: not all)
#     NOT-READY                                 why they are not to be published; not there when they are
#
# It is built from a commit laid out in build/release/tree, never from the files being worked on, and from the commit of
# nativeshvc that release/ENGINE names, laid out in build/release/engine. Every program is looked through before it is
# packaged: check_payload.py finds none of the cartridge's data in it, and check_starts.py nothing that starts another
# program.
#
#   env: REV        the commit (default HEAD)
#        CLEAN=1    compile everything again, not only what changed since the last run
#        NSHVC      nativeshvc's checkout (default ../nativeshvc), 6.36 or later
#        ROM        your ROM (default reference/stuntracefx/): to check the data's MD5, and for check_payload.py
#        MAC_IDENTITY     what signs the Mac's app (default: the Developer ID Application certificate, by its
#                         fingerprint); "-": nothing but the machine's own mark
#        NOTARIZE=1       the Mac's app is notarized, sent to Apple with the account Xcode is signed in to (Xcode, Settings,
#                         Accounts); without it it is not, and macOS stops the player
#        ANDROID_KEYSTORE, ANDROID_KEY_ALIAS, ANDROID_KEY_PASS   the key of the Android releases. Always the same one: an
#                         app is updated only by one with the same key. Default: the one release/android_key.sh made, its
#                         password from the keychain; without that a test key is used
#        ANDROID_HOME, ANDROID_NDK_HOME   default: Homebrew's
#        LINUX_HOST, LINUX_KEEP   the Linux machine (default strutb@192.168.1.23) and the folder on it (srfx-linux)
#        AT_ONCE    systems built at the same time (default 3)
#
# Needs Xcode with the iOS SDK, cmake, ninja, glslangValidator, spirv-cross, dxc (on PATH or nativeshvc's own, in its
# build/tools/dxc), mingw-w64, the Vulkan headers, the Android SDK and NDK with a JDK, and for Linux a Linux machine over
# ssh (release/linux/build-linux.sh says what it needs on it).
set -e
WANT=" $* "
[ $# -gt 0 ] || WANT=" macos windows linux ios android "
for a in "$@"; do
    case $a in macos|windows|linux|ios|android) ;; *) echo "build.sh: macos, windows, linux, ios or android (got $a)" >&2; exit 2;; esac
done
want() { case $WANT in *" $1 "*) return 0;; *) return 1;; esac; }
cd "$(dirname "$0")/.."
ROOT=$PWD
B=$ROOT/build/release
DIST=$B/dist
TREE=$B/tree
ENGINE=$B/engine
LOG=$B/log
MAC_IDENTITY=${MAC_IDENTITY:-E9985B2397FCF7554ACB8A8EC73B3F4F292C92B1}      # Developer ID Application: Strut B, LLC
NSHVC=$(cd "${NSHVC:-../nativeshvc}" && pwd)
ROM=${ROM:-"$ROOT/reference/stuntracefx/Stunt Race FX (USA) (Rev 1).sfc"}
[ -f "$ROM" ] || { echo "build.sh: no ROM at $ROM (ROM)" >&2; exit 1; }
[ -n "$ANDROID_KEYSTORE" ] || [ ! -f "$HOME/srfx-android.keystore" ] || ANDROID_KEYSTORE=$HOME/srfx-android.keystore
if [ -n "$ANDROID_KEYSTORE" ]; then
    [ -f "$ANDROID_KEYSTORE" ] || { echo "build.sh: no file at $ANDROID_KEYSTORE (ANDROID_KEYSTORE)" >&2; exit 1; }
    ANDROID_KEY_ALIAS=${ANDROID_KEY_ALIAS:-release}
    ANDROID_KEY_PASS=${ANDROID_KEY_PASS:-$(security find-generic-password -a release -s "${ANDROID_KEY_ITEM:-srfx-android-key}" -w)}
    export ANDROID_KEYSTORE ANDROID_KEY_ALIAS ANDROID_KEY_PASS
fi
ANDROID_HOME=${ANDROID_HOME:-/opt/homebrew/share/android-commandlinetools}
ANDROID_NDK_HOME=${ANDROID_NDK_HOME:-/opt/homebrew/share/android-ndk}
PATH=$PATH:$NSHVC/build/tools/dxc/bin
export ANDROID_HOME ANDROID_NDK_HOME PATH

# ---- the source, and the engine's ----------------------------------------------------------------
[ -z "$CLEAN" ] || rm -rf "${B:?}/tree" "${B:?}/engine" "${B:?}"/game-*
rm -rf "${LOG:?}"
mkdir -p "$DIST" "$LOG"
lay() {     # REPOSITORY COMMIT DIR: the commit's files into DIR, where only what differs is written, and so compiled again
    rm -rf "${B:?}/new"
    mkdir -p "$B/new" "$3"
    git -C "$1" archive "$2" | tar -x -C "$B/new"
    rsync -rlp --checksum --delete --exclude /build "$B/new/" "$3/"
    rm -rf "${B:?}/new"
}
REV=$(git rev-parse "${REV:-HEAD}^{commit}")
lay "$ROOT" "$REV" "$TREE"
cd "$TREE"
NSHVC_REV=$(cat release/ENGINE)
lay "$NSHVC" "$NSHVC_REV" "$ENGINE"
number() { sed -n "s/^#define NSHVC_VERSION_$1 *//p" "$ENGINE/include/nshvc/nshvc.h"; }
[ $(($(number MAJOR) * 1000 + $(number MINOR))) -ge 6036 ] || { echo "build.sh: nativeshvc 6.36 or later is needed (release/ENGINE)" >&2; exit 1; }
VERSION=$(cat release/VERSION)
case $VERSION in [0-9]*.[0-9]*) ;; *) echo "build.sh: release/VERSION is like 1.2 (got $VERSION)" >&2; exit 2;; esac
VERSION_CODE=$((${VERSION%%.*} * 1000 + 1$(printf '%s000' "${VERSION#*.}" | cut -c1-3) - 1000))        # (0.9 is 900, 1.25 is 1250)
export VERSION VERSION_CODE
NAME=StuntRaceFX-$VERSION
PRODUCT="Stunt Race FX"
echo "$PRODUCT $VERSION, from $REV, on nativeshvc $(number MAJOR).$(number MINOR).$(number PATCH)"

# ---- the data, once: is it what the game expects? --------------------------------------------------
make -s -C native/stuntracefx/tools
build/srfx_convert "$ROM" "$B/srfxdata.bin" > "$B/data_md5.h"
cmp -s "$B/data_md5.h" native/setup/convert/data_md5.h ||
    { echo "build.sh: the converters make other data than native/setup/convert/data_md5.h names (see its first line)" >&2; exit 1; }

# ---- the game, for every system ----------------------------------------------------------------------
# game NAME CMAKE-ARGS...: in a folder of its own, all it says in a file
AT_ONCE=${AT_ONCE:-3}
JOBS=$((($(sysctl -n hw.ncpu) + AT_ONCE - 1) / AT_ONCE))
game() {
    name=$1; shift
    if ! { cmake -S native/stuntracefx -B "$B/game-$name" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNSHVC_ROOT="$ENGINE" \
               "-DCMAKE_C_FLAGS=-ffile-prefix-map=$B/=" "$@" &&
           cmake --build "$B/game-$name" -j $JOBS; } > "$LOG/$name.log" 2>&1; then
        grep -E "error|Error" "$LOG/$name.log" | head -20 >&2
        echo "build.sh: $name did not build ($LOG/$name.log)" >&2
        return 1
    fi
    echo "built $name"
}
mac() { game macos-$1 -DNSHVC_HOST=macos -DNSHVC_RENDER=metal -DCMAKE_OSX_ARCHITECTURES=$1 -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 "-DCMAKE_OBJC_FLAGS=-ffile-prefix-map=$B/="; }
ios() { game ios -DNSHVC_HOST=ios -DNSHVC_RENDER=metal -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 "-DCMAKE_OBJC_FLAGS=-ffile-prefix-map=$B/="; }
windows() { game windows -DNSHVC_HOST=windows -DNSHVC_RENDER=d3d12 -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres; }
android() { game android-$1 -DNSHVC_HOST=android -DNSHVC_RENDER=vulkan \
    "-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" -DANDROID_ABI=$1 -DANDROID_PLATFORM=android-26; }
# on the Linux machine, against Ubuntu 22.04's C library
linux() {
    H=${LINUX_HOST:-strutb@192.168.1.23} W=${LINUX_KEEP:-srfx-linux}
    if ! { ssh -o BatchMode=yes "$H" "mkdir -p $W/src $W/nshvc $W/vk" &&
           rsync -a --delete --exclude /build --include /native/ --include '/native/stuntracefx/***' --include '/native/setup/***' --include '/release/***' \
               --exclude '*' "$TREE/" "$H:$W/src/" &&
           rsync -a --delete --exclude /build --exclude /docs "$ENGINE/" "$H:$W/nshvc/" &&
           rsync -aL --delete "$(brew --prefix)/include/vulkan" "$(brew --prefix)/include/vk_video" "$H:$W/vk/" &&
           ssh -o BatchMode=yes "$H" "sh $W/src/release/linux/build-linux.sh $W" &&
           rsync -a --delete "$H:$W/out-amd64/" "$B/game-linux-x86_64/" &&
           rsync -a --delete "$H:$W/out-arm64/" "$B/game-linux-arm64/"; } > "$LOG/linux.log" 2>&1; then
        tail -20 "$LOG/linux.log" >&2
        echo "build.sh: Linux did not build ($LOG/linux.log)" >&2
        return 1
    fi
    grep "needs glibc" "$LOG/linux.log"
}
LINES=$B/games.txt
{
    if want macos; then echo "mac arm64"; echo "mac x86_64"; fi
    if want android; then echo "android arm64-v8a"; echo "android x86_64"; fi
    ! want ios || echo "ios"
    ! want windows || echo "windows"
} > "$LINES"
# AT_ONCE of them side by side; Linux beside them, on its own machine
rm -f "$B/failed"
! want linux || { linux || echo linux >> "$B/failed"; } &
i=0
while [ $i -lt "$AT_ONCE" ]; do
    awk -v n="$AT_ONCE" -v i=$i 'NR % n == i' "$LINES" | while read -r what arch; do
        "$what" $arch < /dev/null || echo "$what $arch" >> "$B/failed"
    done &
    i=$((i + 1))
done
wait
[ ! -f "$B/failed" ] || exit 1

# ---- packaged ----------------------------------------------------------------------------------------
LLVM=$(ls -d "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*/bin | head -1)
P=$B/packed                             # what goes into the downloads, in the open: what is looked through
rm -rf "${P:?}"
mkdir -p "$P"
WHY=                                    # why they are not to be published
why() { WHY="$WHY$1
"; echo "build.sh: $1" >&2; }
[ $# = 0 ] || why "not all of them"

readme() {      # README.txt of a folder: for Windows and Linux. PROGRAM NEEDS HOME SYSTEM-SAVES
    cat <<EOF
STUNT RACE FX $VERSION

$2

Start "$1". The first time, it asks for your own ROM of the Super Nintendo cartridge,
Stunt Race FX (USA) (Rev 1), .sfc or .smc, checks it by MD5
(128b316a74caf17fdc216b3ab46d4a9a) and makes the game's data from it, in the folder "data"
here. The ROM is not needed after that, and you can archive or remove it.

A keyboard or a game controller drives. Escape, or Select and Start together, opens the
pause screen, which shows and changes what every key and button does. F11 or Alt+Enter
switches between full screen and a window.

Your records and settings are in the folder "save" here, so a copy of this folder has them.
Deleting it deletes them.

A new version: unpack it over this folder, and it goes on with your data and saves. Unpacked
anywhere else, it copies both from here the first time it is started, as long as this folder
is still there.

Where this folder cannot be written, the data is in $3 and the saves are in
$4 instead.
EOF
}

APP="$P/macos/$PRODUCT.app"
if want macos; then
    mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
    M=stuntracefx.app/Contents
    lipo -create "$B/game-macos-arm64/$M/MacOS/stuntracefx" "$B/game-macos-x86_64/$M/MacOS/stuntracefx" -output "$APP/Contents/MacOS/$PRODUCT"
    strip -S "$APP/Contents/MacOS/$PRODUCT"
    cp "$B/game-macos-arm64/$M/Resources/AppIcon.icns" "$APP/Contents/Resources/"
    cp -R "$B/game-macos-arm64/$M/Resources/shaders" "$APP/Contents/Resources/shaders"
    sed "s/@VERSION@/$VERSION/g" release/macos-Info.plist > "$APP/Contents/Info.plist"
    plutil -lint -s "$APP/Contents/Info.plist"
    printf 'APPL????' > "$APP/Contents/PkgInfo"
    if [ "$MAC_IDENTITY" = - ]; then
        why "the Mac's app is not signed (MAC_IDENTITY)"
        codesign --force --sign - "$APP"
    else
        codesign --force --sign "$MAC_IDENTITY" --options runtime --timestamp "$APP"
    fi
    codesign --verify --deep --strict "$APP"
fi
if want windows; then
    F="$P/windows/$PRODUCT"
    mkdir -p "$F"
    x86_64-w64-mingw32-strip -o "$F/$PRODUCT.exe" "$B/game-windows/stuntracefx.exe"
    cp -R "$B/game-windows/shaders" "$F/shaders"
    readme "$PRODUCT.exe" "For Windows 10 or later, 64-bit, with a graphics driver for Direct3D 12 or 11." \
        '%LOCALAPPDATA%\Stunt Race FX\data' '%APPDATA%\stunt-race-fx' | sed 's/$/\r/' > "$F/README.txt"
fi
if want linux; then
    for ARCH in x86_64 arm64; do
        F="$P/linux-$ARCH/$PRODUCT"
        mkdir -p "$F"
        cp "$B/game-linux-$ARCH/stuntracefx" "$F/$PRODUCT"
        cp -R "$B/game-linux-$ARCH/shaders" "$B/game-linux-$ARCH/icon.png" "$B/game-linux-$ARCH/icon.argb" "$F/"
        chmod 755 "$F/$PRODUCT"
        readme "$PRODUCT" "For Linux with glibc 2.35 or later, X11 or XWayland and a Vulkan driver; GTK 3 for the first launch." \
            '~/.local/share/Stunt Race FX/data' '~/.local/share/stunt-race-fx' > "$F/README.txt"
    done
fi
if want ios; then
    F="$P/ios/Payload/$PRODUCT.app"
    I=$B/game-ios/stuntracefx.app
    mkdir -p "$F"
    xcrun vtool -show-build "$I/stuntracefx" | grep -q 'platform IOS$' || { echo "build.sh: the iPhone game is not built for a device" >&2; exit 1; }
    strip -S -o "$F/$PRODUCT" "$I/stuntracefx"
    codesign --remove-signature "$F/$PRODUCT" 2>/dev/null || true
    cp "$I/Assets.car" "$F/"
    cp -R "$I/shaders" "$F/shaders"
    sed "s/@VERSION@/$VERSION/g" release/ios-Info.plist > "$F/Info.plist"
    plutil -lint -s "$F/Info.plist"
    printf 'APPL????' > "$F/PkgInfo"
fi
if want android; then
    [ -n "$ANDROID_KEYSTORE" ] || why "the Android apps are signed with a test key (release/android_key.sh makes the real one)"
    mkdir -p "$P/android"
    release/android.sh "$B/game-android-arm64-v8a" arm64-v8a "$P/android/arm64.apk"
    release/android.sh "$B/game-android-x86_64" x86_64 "$P/android/x86_64.apk"
fi

# ---- looked through -------------------------------------------------------------------------------------
rm -f "$B/failed"
for d in "$P"/* "$P"/android/*.apk; do
    n=$(basename "$d")
    [ "$n" != android ] || continue
    { python3 release/check_payload.py "$ROM" native/stuntracefx/tools/assets.csv "$B/srfxdata.bin" "$d" > "$LOG/check-$n.log" 2>&1 &&
          python3 release/check_starts.py "$LLVM" "$d" >> "$LOG/check-$n.log" 2>&1 || echo "$n" >> "$B/failed"
      sed "s/^/$n: /" "$LOG/check-$n.log"; } &
done
wait
[ ! -f "$B/failed" ] || { echo "build.sh: not packaged" >&2; exit 1; }

# the Mac's app sent to Apple's notary service and fetched back with its ticket, into notary/done: as an archive Xcode
# would make, which it sends with the Apple account it is signed in to, so no password or key is kept for this
notarize() {
    W=$B/notary
    AR="$W/srfx.xcarchive"
    rm -rf "${W:?}"
    mkdir -p "$AR/Products/Applications"
    ditto "$APP" "$AR/Products/Applications/Stunt Race FX.app"
    TEAM=$(codesign -dvv "$APP" 2>&1 | sed -n 's/^TeamIdentifier=//p')
    HEAD='<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>'
    cat > "$AR/Info.plist" <<EOF
$HEAD
<key>ApplicationProperties</key><dict>
<key>ApplicationPath</key><string>Applications/Stunt Race FX.app</string>
<key>CFBundleIdentifier</key><string>com.strutb.stuntracefx</string>
<key>CFBundleShortVersionString</key><string>$VERSION</string>
<key>CFBundleVersion</key><string>$VERSION</string>
<key>Team</key><string>$TEAM</string>
</dict>
<key>ArchiveVersion</key><integer>2</integer>
<key>CreationDate</key><date>$(date -u +%Y-%m-%dT%H:%M:%SZ)</date>
<key>Name</key><string>Stunt Race FX</string>
<key>SchemeName</key><string>Stunt Race FX</string>
</dict></plist>
EOF
    cat > "$W/options.plist" <<EOF
$HEAD
<key>method</key><string>developer-id</string>
<key>destination</key><string>upload</string>
<key>teamID</key><string>$TEAM</string>
<key>signingStyle</key><string>manual</string>
<key>signingCertificate</key><string>$MAC_IDENTITY</string>
</dict></plist>
EOF
    xcodebuild -exportArchive -archivePath "$AR" -exportOptionsPlist "$W/options.plist" -exportPath "$W/sent" || return 1
    for n in $(seq 1 60); do            # (usually a minute; it fails until Apple has answered)
        xcodebuild -exportNotarizedApp -archivePath "$AR" -exportPath "$W/done" && return 0
        sleep 10
    done
    return 1
}

# ---- the downloads ----------------------------------------------------------------------------------------
drop() { rm -f "${DIST:?}"/StuntRaceFX-*-"$1"; }      # (an earlier version's)
if want macos; then
    drop macOS.zip
    Z=$DIST/$NAME-macOS.zip
    if [ -n "$NOTARIZE" ] && [ "$MAC_IDENTITY" != - ]; then
        notarize > "$LOG/notary.log" 2>&1 || { tail -30 "$LOG/notary.log" >&2; echo "build.sh: not notarized ($LOG/notary.log)" >&2; exit 1; }
        APP="$B/notary/done/$PRODUCT.app"
        codesign --verify --deep --strict "$APP"
        xcrun stapler validate -q "$APP"
        echo "notarized"
    else
        why "the Mac's app is not notarized (NOTARIZE=1)"
    fi
    ditto -c -k --keepParent "$APP" "$Z"
fi
if want windows; then
    drop Windows.zip
    (cd "$P/windows" && zip -qrX "$DIST/$NAME-Windows.zip" "$PRODUCT")
fi
if want linux; then
    for ARCH in x86_64 arm64; do
        drop Linux-$ARCH.tar.gz
        COPYFILE_DISABLE=1 tar --no-xattrs --no-mac-metadata --uid 0 --gid 0 --uname root --gname root -czf "$DIST/$NAME-Linux-$ARCH.tar.gz" \
            -C "$P/linux-$ARCH" "$PRODUCT"
    done
fi
if want ios; then
    drop iOS.ipa
    (cd "$P/ios" && zip -qrX "$DIST/$NAME-iOS.ipa" Payload)
fi
if want android; then
    for ARCH in arm64 x86_64; do
        drop Android-$ARCH.apk
        cp "$P/android/$ARCH.apk" "$DIST/$NAME-Android-$ARCH.apk"
    done
fi
if [ $# = 0 ]; then echo "$REV" > "$DIST/REV"; else : > "$DIST/REV"; fi
if [ -n "$WHY" ]; then printf '%s' "$WHY" > "$DIST/NOT-READY"; else rm -f "$DIST/NOT-READY"; fi
ls -la "$DIST"
