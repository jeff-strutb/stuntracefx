#!/bin/sh
# release/publish.sh: build the downloads (build.sh) and publish them on the repository's Releases page as vVERSION
# (release/VERSION).
#
# The release is tagged at HEAD as it is when this starts, which must already be on GitHub. Running it
# again at the same version replaces that release's files.
#
# Usage: release/publish.sh [--dry-run] [--no-build]
#   --dry-run   the notes and the files, nothing published
#   --no-build  publish what is in build/release/dist, which must have been built from HEAD
#               (build.sh writes the commit to dist/REV): for files checked before the release
# It needs the Android key (android_key.sh, once), and Xcode signed in to the team's account, which notarizes the Mac's app.
set -e
cd "$(dirname "$0")/.."
DRY=0 BUILD=1
for a in "$@"; do
    case $a in
        --dry-run) DRY=1 ;;
        --no-build) BUILD=0 ;;
        *) echo "publish: unknown argument $a" >&2; exit 2 ;;
    esac
done
VERSION=$(cat release/VERSION)
TAG=v$VERSION
DIST=build/release/dist
NAME=StuntRaceFX-$VERSION
set -- "$DIST/$NAME-macOS.zip" "$DIST/$NAME-Windows.zip" "$DIST/$NAME-Linux-x86_64.tar.gz" "$DIST/$NAME-Linux-arm64.tar.gz" \
    "$DIST/$NAME-iOS.ipa" "$DIST/$NAME-Android-arm64.apk" "$DIST/$NAME-Android-x86_64.apk"

if [ $DRY = 0 ] && [ -n "$(git status --porcelain -- release native)" ]; then
    echo "publish: release/ or native/ has uncommitted changes; commit them first" >&2
    exit 1
fi
REV=$(git rev-parse HEAD)          # the commit checked here is the one tagged, whatever lands meanwhile
if [ $DRY = 0 ]; then
    git fetch -q origin
    git merge-base --is-ancestor "$REV" origin/main || { echo "publish: HEAD is not on origin/main; push it first" >&2; exit 1; }
fi
if [ $BUILD = 1 ]; then
    CLEAN=1 NOTARIZE=1 REV=$REV VERSION=$VERSION release/build.sh
fi
if [ $DRY = 0 ]; then
    [ "$(cat $DIST/REV 2>/dev/null)" = "$REV" ] || { echo "publish: the files in $DIST are not built from HEAD ($REV); build them first" >&2; exit 1; }
    [ ! -f $DIST/NOT-READY ] || { echo "publish: not to be published:" >&2; cat $DIST/NOT-READY >&2; exit 1; }
    for f in "$@"; do [ -f "$f" ] || { echo "publish: no $f" >&2; exit 1; }; done
fi

NOTES=$(mktemp)
cat > "$NOTES" <<EOF
A native build of **Stunt Race FX** (Super Nintendo, 1994): the game as C, compiled for your device, with nothing emulated and everything drawn by the GPU.

**The download is the finished game; since 1.3 there is no Builder any more.** The first time you start it, it asks for your own ROM of the cartridge, checks it by MD5 and makes the game's data from it in a moment. The ROM is asked for once: after that you can archive or remove it, and new versions do not ask for it again. The game's data is copyrighted, so it is not included.

### New in $VERSION
- **Aqua Tunnel's water on the windscreen**: seen from inside the car, the drops splash over the view at the tunnel's entrance as on the cartridge, and in the rain too (#28).
- **Sparks from the exhaust** when you boost or go very fast, and from a hard landing (#28).
- **Far opponents keep their tyres** where they belong on the car; they came loose or bunched up in one spot (#27).
- **The opponent selection in Speed Trax** no longer flickers, nor leaves a strip of picture along the bottom of its window (#26).

If you have 1.3, put this in its place: it goes on with your data and saves, and does not ask for the ROM.

### Download
- **macOS** (12 or later, Apple silicon and Intel): \`$NAME-macOS.zip\`. Unzip it, move Stunt Race FX to a folder of its own or to Applications, and open it.
- **Windows** (10 or later, 64-bit, Direct3D 12 or 11): \`$NAME-Windows.zip\`. Unzip all of it and open \`Stunt Race FX.exe\`. It is not signed: if SmartScreen stops it, choose More info, then Run anyway.
- **Linux** (glibc 2.35 or later, X11 or XWayland, Vulkan; GTK 3 for the first launch): \`$NAME-Linux-x86_64.tar.gz\` for PCs and the Steam Deck, \`$NAME-Linux-arm64.tar.gz\` for 64-bit ARM. Unpack it and open \`Stunt Race FX\`. Add to Applications, at the end of the setup, puts it in your desktop's menu, where Steam's Add a Non-Steam Game finds it.
- **Android** (8 or later, with Vulkan): \`$NAME-Android-arm64.apk\` for nearly every phone and tablet, \`$NAME-Android-x86_64.apk\` for a 64-bit Intel or AMD processor. Copy it and your ROM to the device and open it there.
- **iPhone and iPad** (iOS 15 or later): \`$NAME-iOS.ipa\`. It is unsigned: sign and install it with a tool such as AltStore or Sideloadly and your own Apple ID, and put your ROM in Files. An IPA signed with a free Apple ID has to be signed again every 7 days, which the tool does; the game's data and your saves stay as long as you use the same Apple ID and do not delete the app.

### If you have a game made by the Builder
- **Mac:** put this app where the old one is. Your records and settings are in \`stunt-race-fx-save\` beside it, and it goes on with them.
- **Windows and Linux:** unpack this over the old game's folder, and it goes on with the \`save\` folder there.
- Anywhere else, it copies the saves the first time from where the Builder puts the game by itself (Applications in your home folder on the Mac, \`Documents\\Games\` on Windows, \`~/Games\` on Linux). If yours is in another place, copy its save folder to the same place beside this one.
- **Android:** a game you built yourself was signed with a key of its own, so this one cannot be installed over it. Uninstall the old one first. **That deletes its saves.** From 1.3 on, updates install over it and keep them.
- **iPhone and iPad:** signed with the same Apple ID and bundle identifier it installs over the old one and keeps the saves.

### What it needs
| Your dump | MD5 |
|---|---|
| The No-Intro ROM of Stunt Race FX (USA) (Rev 1), \`.sfc\` (a \`.smc\` with a copier's 512-byte header is accepted) | \`128b316a74caf17fdc216b3ab46d4a9a\` |

The first release (Rev 0) and the European and Japanese cartridges are not supported yet.

### Features
- **Native**: the game's own C for your machine, no emulator; its 3D is drawn by the GPU (Metal on the Mac, iPhone and iPad, Direct3D 12 or 11 on Windows, Vulkan on Linux and Android).
- **Any window, any shape**: the race and the menus fill the window, wide or tall, and the 3D is drawn at the window's own resolution, sharp at any size.
- **60 frames a second, and more**: the race runs the cartridge's own physics step for step, and the 3D is drawn on every frame between its steps (up to 120 a second on ProMotion iPhones and iPads).
- **The courses' ground as polygon scenery**: green polygon mountains, oceans of waves, snowfields, to the horizon; solid 3D tyres and trees, and no distance where the scenery is cut off.
- **Its own pause screen** (Start in a race, Escape, Select + Start, or the corner button on phones and tablets): remap the keyboard and each player's controller, choose Original or Modern controls, switch the camera, switch full screen, show or hide the FPS counter, quit the race, and go back to the title; on phones and tablets, a menu with the same choices for touch.
- **Every camera view, and one from above**: Select (Tab on the keyboard) or the pause screen's CAMERA button steps the race through the cartridge's camera views and an angled view from above; on phones and tablets the view button beside the pause button switches between the view behind the car and the view from above.
- **Depth-tested 3D**: the courses, cars and scenery drawn at their true depths, the cars riding on the track itself.
- **Touch controls** on phones and tablets: a steering wheel under your right thumb, brake and boost pedals under your left, the gas held for you while you drive, a pause button; swipes and taps in the menus.
- **Game controllers** and the keyboard, on every system.
- **Records kept** as the cartridge's battery saved them, in the game's own folder.

### Where things are
- **Records and settings** are in the game's own folder: \`save\` beside the game on Windows and Linux, \`stunt-race-fx-save\` beside the app on the Mac (not inside it, so the app's signature stays valid). Only where that place cannot be written are they in the system's folder instead (Application Support, AppData, \`~/.local/share\`). On phones and tablets they are in the app. Deleting that folder, or the app on a phone, deletes them.
- **The game's data** is in \`data\` beside the game on Windows and Linux, and in \`~/Library/Application Support/Stunt Race FX\` on the Mac.
- **Updating:** a new version unpacked over the old one goes on with both. Unpacked elsewhere, start it once before you delete the old one, so that it can copy them.

Source: [native/](https://github.com/jeff-strutb/stuntracefx/tree/$REV/native).
EOF

if [ $DRY = 1 ]; then
    cat "$NOTES"
    ls -la "$@" || true
    [ ! -f $DIST/NOT-READY ] || { echo "not to be published yet:"; cat $DIST/NOT-READY; }
    rm -f "$NOTES"
    exit 0
fi
if gh release view "$TAG" >/dev/null 2>&1; then
    # the same version again: its tag moves to the source these files are from
    git tag -f "$TAG" "$REV" >/dev/null
    git push -q -f origin "refs/tags/$TAG"
    gh release upload "$TAG" "$@" --clobber
    gh release edit "$TAG" --notes-file "$NOTES"
else
    gh release create "$TAG" "$@" --target "$REV" --title "Stunt Race FX $VERSION" --notes-file "$NOTES"
fi
rm -f "$NOTES"
gh release view "$TAG" --json url -q .url
