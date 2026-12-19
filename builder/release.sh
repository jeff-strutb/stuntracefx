#!/bin/sh
# builder/release.sh: build Stunt Race FX Builder for macOS, Windows and Linux
# and publish them on the repository's GitHub Releases page as vVERSION.
#
# VERSION: 1.2 unless set. The release is tagged at HEAD as it is when this
# starts, which must already be on GitHub. Running it again at the same
# version replaces the files of that release.
#
# --no-build publishes the zips already in build/builder/dist, which must
# have been built from HEAD (build.sh writes the commit to dist/REV): for
# zips built and checked before the release.
#
# Usage: builder/release.sh [--dry-run] [--no-build]
set -e
cd "$(dirname "$0")/.."
DRY=0 BUILD=1
for a in "$@"; do
    [ "$a" = --dry-run ] && DRY=1
    [ "$a" = --no-build ] && BUILD=0
done

VERSION=${VERSION:-1.2}
TAG=v$VERSION
DIST=build/builder/dist
MAC=$DIST/StuntRaceFXBuilder-$VERSION-macOS.zip
WIN=$DIST/StuntRaceFXBuilder-$VERSION-Windows.zip
LINUX_X64=$DIST/StuntRaceFXBuilder-$VERSION-Linux-x86_64.tar.gz
LINUX_ARM=$DIST/StuntRaceFXBuilder-$VERSION-Linux-arm64.tar.gz

if [ -n "$(git status --porcelain -- builder native/stuntracefx)" ]; then
    echo "release: builder/ or native/stuntracefx/ has uncommitted changes; commit them first" >&2
    exit 1
fi
git fetch -q origin
REV=$(git rev-parse HEAD)          # the commit checked here is the one tagged, whatever lands meanwhile
if [ $DRY = 0 ] && ! git merge-base --is-ancestor $REV origin/main; then
    echo "release: HEAD is not on origin/main; push it first" >&2
    exit 1
fi

if [ $BUILD = 1 ]; then
    VERSION=$VERSION REV=$REV builder/build.sh
elif [ "$(cat $DIST/REV 2>/dev/null)" != "$REV" ] || [ ! -f $MAC ] || [ ! -f $WIN ] || [ ! -f $LINUX_X64 ] || [ ! -f $LINUX_ARM ]; then
    echo "release: the zips in $DIST are not built from HEAD ($REV); build them first" >&2
    exit 1
fi

NOTES=$(mktemp)
cat > $NOTES <<EOF
Stunt Race FX Builder makes a native build of **Stunt Race FX** (Super Nintendo, 1994) from your own copy of the cartridge: the game as C, compiled for your machine and running on nativeshvc, with everything drawn by the GPU. On a Mac it builds the game for the Mac, or for the iPhone and iPad; on Windows, for Windows; on Linux, for Linux.

The game's data is copyrighted, so the builder does not include it: you provide your ROM, the builder checks it by MD5, takes the data the game reads from it (the ROM's code is not used: the C stands for it), and produces a game that runs on its own. The ROM is not needed once the build is done.

### New in 1.2
- **TITLE SCREEN on the pause screen**: leaves the race and goes straight back to the title (on a computer).
- **Speed Trax records**: the first page is headed BEST TOTAL, as on the cartridge, instead of always saying EASY RIDE.
- **The menu after a race**: the last race's picture no longer stays behind the course menu.
- **Aqua Tunnel**: the sea bed no longer sits over the road when the course follows another in a championship.
- **White Land**: the gray wall across the first corner is gone.
- **Rain**: the raindrops are drawn in front of the 3D in every view.
- **After the finish**: rival cars no longer vanish and leave their tyres on the track.
- **Updating**: build again from your ROM with this builder, into the same place; its records and settings stay.

### New in 1.1
- **Faster on laptops and integrated graphics**: the 3D is smoothed with 4 samples a pixel instead of 8, the race is drawn in one pass, the game builds the next picture while the GPU draws the last, and the shaders do less work for each pixel.
- **Direct3D 11 on Windows**: where Direct3D 12 is not available, the game draws with Direct3D 11 on its own.
- **Native from end to end**: the HUD, the menus, the course screen and the results are drawn by the game itself, with its art as pictures; the music and sound effects are played by the game's own sound code; and the Super FX's work is plain C, with nothing of the cartridge's chip left in it.
- **The data converted once**: the builder turns the ROM's data into the game's own files as it builds, and the game loads them as they are. To update a game built with an earlier version, build again into the same place; its records and settings stay.

### New in 1.0
- **Every camera view**: Select (Tab by default) steps through the cartridge's own camera points (near, far, in the car, and the high view behind the car that L + R + Select gave on the cartridge), then the view from above, then back to the first. The pause screen's CAMERA button names the view in use (NEAR, FAR, IN-CAR, HIGH or ISOMETRIC) and steps the same cycle.
- **A list of the controls** on the pause screen in place of the controller drawing: each control's job on the left, its key or button on the right, for player 1 or 2; choose a row to remap it.
- **The window's edges**: trees and other objects stay drawn up to the edge of a wide window instead of popping out, and textures are laid on in perspective, so they no longer wobble near the edges.
- **The HUD lines up**: the map and boost gauge, the race time and the time left sit on the outer edges of the panel boxes at any window shape; the race time no longer jumps at the start, and the start lamp sits at the window's left with its lights appearing in place.
- **The view from above** no longer shows the green arrows for cars behind you.
- **A smooth pause screen**: its blur is made in one picture on the GPU, and the first opening no longer freezes; the game's shaders are made ready as it starts, so no race or view stalls the first time it is shown.
- **iPhone and iPad up to 120 frames a second** on ProMotion displays (60 on others), where it was held at 30.

### New in 0.995
- **Select switches the camera**: in a one-player race, Select (Tab on the keyboard by default, and it can be remapped like any button) switches between the view behind the car and the isometric view; the pause screen has a CAMERA button that does the same.
- **No corner buttons on a computer**: the pause and view buttons in the window's corner are only on the iPhone and iPad; on a computer the pause screen opens with Start or Escape.
- **The HUD's map and race time** go to the HUD's left and right edges with the rest of it, instead of sitting in the middle of a wide window.
- **DualSense on Windows**: a DualSense (and any other controller) that Windows presents as a standard gamepad but that is not an Xbox controller is now read; before, it could be missed altogether.
- **The mouse pointer** hides over the game's window after 2 seconds without moving, and comes back when you move it.

### New in 0.993
- **Modern controls are the default**: a new game steers with the whole range of the stick or the touch wheel; ORIGINAL is one switch away on the pause screen. A game that already has a choice saved keeps it.
- **Aqua Tunnel**: the grey slabs 0.992 left over the road are gone; only the tube's open ramps are closed in, in their own shape, so you cannot see inside them from outside.

### New in 0.992
- **Modern controls**: an ORIGINAL / MODERN switch on the pause screen. Modern steers across the whole range with the stick or the touch wheel, from a gentle turn to the sharpest, with no need for L and R; on the keyboard and the d-pad a held direction builds from a gentle turn to the sharp one. Modern is the default; Original, the game as it was, is a choice on the pause screen.
- **Start opens the pause screen** during a race, in place of the cartridge's own pause; QUIT RACE is on the pause screen on every system.
- **The pause screen by controller alone**: every item can be reached, chosen and left with a controller, whatever has been remapped.
- **Controls named for what they do**: each tag on the pause screen says what its button does in the game (ACCELERATE, BRAKE, BOOST and so on), with a line to the button and the key or button bound to it beneath.
- **Controllers that just work**: any connected controller drives in a one-player game, so a controller is never ignored because another device was found first; a player keeps their controller when another is plugged in or removed; a device that reports a button held when it appears no longer takes over.
- **More controllers on Windows and Linux**: Windows sees controllers beyond the Xbox kind (DualShock, DualSense, Switch Pro and others), and Linux reads each controller's own layout.
- **Windows draws with Direct3D 12**: no Vulkan driver is needed.
- **Saves travel with the game**: records and settings are kept in the game's own folder, so a copied game carries them; saves from earlier builds are carried over the first time, and a rebuild never deletes them.
- **Lake Side**: the road at the start no longer shows the lake's colour through it, and the lake is drawn as water, with waves.
- **Aqua Tunnel**: the sky stays through the tube, with no black on the way out, and the tube's mouths are closed in.
- **Bonus courses**: the truck's wheels stand on the road.
- **After the credits**: a cup started without closing the game no longer has a black HUD and pause screen.

### Features
- **Native**: the game's own C for your machine, no emulator; its 3D is drawn by the GPU (Metal on the Mac, iPhone and iPad, Direct3D 12 on Windows, or Direct3D 11 where 12 is missing, Vulkan on Linux).
- **Any window, any shape**: the race and the menus fill the window, wide or tall, and the 3D is drawn at the window's own resolution, sharp at any size.
- **60 frames a second, and more**: the race runs the cartridge's own physics step for step, and the 3D is drawn on every frame between its steps (up to 120 a second on ProMotion iPhones and iPads).
- **The courses' ground as polygon scenery**: green polygon mountains, oceans of waves, snowfields, to the horizon; solid 3D tyres and trees, and no distance where the scenery is cut off.
- **Its own pause screen** (Start in a race, Escape, Select + Start, or the corner button on the iPhone and iPad): remap the keyboard and each player's controller, choose Original or Modern controls, switch the camera, switch full screen, show or hide the FPS counter, quit the race, and go back to the title; on the iPhone and iPad, a menu with the same choices for touch.
- **Every camera view, and one from above**: Select (Tab on the keyboard) or the pause screen's CAMERA button steps the race through the cartridge's camera views and an angled view from above; on the iPhone and iPad the view button beside the pause button switches between the view behind the car and the view from above.
- **Depth-tested 3D**: the courses, cars and scenery drawn at their true depths, the cars riding on the track itself.
- **Touch controls** on the iPhone and iPad: a steering wheel under your right thumb, brake and boost pedals under your left, the gas held for you while you drive, a pause button; swipes and taps in the menus.
- **Game controllers** and the keyboard, on every system.
- **Records kept** as the cartridge's battery saved them, in the game's own folder so a copied game carries them (see Playing), and a rebuild never loses them.

### Download
- **macOS** (12 or later, Apple silicon and Intel; the game it builds needs the same): \`StuntRaceFXBuilder-$VERSION-macOS.zip\`. Unzip and open Stunt Race FX Builder. It is not notarized: if macOS refuses to open it, Control-click it and choose Open, or allow it in System Settings, Privacy & Security.
- **Windows** (10 or later, 64-bit; the game it builds needs the same, and a graphics driver with Direct3D 12 or 11; no Vulkan driver is needed): \`StuntRaceFXBuilder-$VERSION-Windows.zip\`. Unzip it and run \`StuntRaceFXBuilder.exe\` from the unzipped folder (the \`game\` folder beside it holds the game's code). It is not signed: if SmartScreen stops it, choose More info, then Run anyway.
- **Linux** (x86_64 or arm64; glibc 2.35 or later, which is Ubuntu 22.04, Debian 12, Fedora 36 and anything newer; X11 or XWayland; a graphics driver with Vulkan; GTK 3 for the builder's window): \`StuntRaceFXBuilder-$VERSION-Linux-x86_64.tar.gz\` or \`StuntRaceFXBuilder-$VERSION-Linux-arm64.tar.gz\`. Extract it and run \`StuntRaceFXBuilder\` in the extracted folder (the \`game\` folder beside it holds the game's code). Without a desktop it builds from the terminal: \`./StuntRaceFXBuilder --rom YOUR_ROM.sfc --dest FOLDER --build\`. Run the builder, not the program in its \`game\` folder: that is the builder's copy of the game, without its data.
- **Steam Deck**: in Desktop Mode, run the Linux x86_64 builder and build the game; then in Steam choose Add a Non-Steam Game and pick \`Stunt Race FX\` in the folder it made, to play it in Gaming Mode. It starts full screen.

### What it needs
| Your dump | MD5 |
|---|---|
| The No-Intro ROM of Stunt Race FX (USA) (Rev 1), \`.sfc\` (a \`.smc\` with a copier's 512-byte header is accepted) | \`128b316a74caf17fdc216b3ab46d4a9a\` |

The first release (Rev 0) and the European and Japanese cartridges are not supported yet.

### What it makes
- Mac: \`Stunt Race FX.app\`.
- iPhone and iPad (iOS 15 or later), from the Mac builder: \`Stunt Race FX.ipa\`. When your Mac has Xcode signing (a development certificate with a provisioning profile for it), the .ipa is signed with it, ready to install from Xcode (Devices and Simulators) or Apple Configurator. Otherwise the builder says so in red and the .ipa is unsigned, for you to sign and install with a tool such as AltStore or Sideloadly.
- Windows: a folder, \`Stunt Race FX\`, with \`Stunt Race FX.exe\` in it.
- Linux: a folder, \`Stunt Race FX\`, with the program \`Stunt Race FX\` in it, and \`Stunt Race FX.desktop\` to copy to \`~/.local/share/applications\` to list the game with your other programs.

### Playing
- A keyboard or a game controller drives; on the iPhone and iPad, touch, or a game controller. The pause screen shows and changes what each key and button does (on a computer).
- Full screen is the default; the pause screen's FULL SCREEN switches to a window and back, as do View, Enter Full Screen (Control-Command-F) on a Mac and Alt+Enter or F11 on Windows and Linux.
- Records and settings live in the game's own folder, so a built game copied to another machine or drive carries them: a folder named \`save\` inside the game's folder on Windows and Linux, \`stunt-race-fx-save\` beside the app on the Mac (not inside it, so the app's signature stays valid). Where that place cannot be written (a read-only disk, Program Files, a disk image, an app run from a quarantined download) they are kept in the system's folder instead (Application Support on macOS, AppData on Windows, ~/.local/share on Linux). Records and settings an earlier build kept in the system's folder are copied into the game's the first time, and the originals are left where they were. The iPhone and iPad keep them in the app's own data. Rebuilding with the builder into the same place updates the game and leaves the saves alone; copying a game over another by hand, or deleting its folder, is not the builder's to guard.

Source: [builder/](https://github.com/jeff-strutb/stuntracefx/tree/$REV/builder), [native/stuntracefx/](https://github.com/jeff-strutb/stuntracefx/tree/$REV/native/stuntracefx).
EOF

if [ $DRY = 1 ]; then
    cat $NOTES
    ls -la $MAC $WIN $LINUX_X64 $LINUX_ARM
    rm -f $NOTES
    exit 0
fi
if gh release view $TAG >/dev/null 2>&1; then
    # the same version again: its tag moves to the source these files are from
    git tag -f $TAG $REV >/dev/null
    git push -q -f origin refs/tags/$TAG
    gh release upload $TAG $MAC $WIN $LINUX_X64 $LINUX_ARM --clobber
    gh release edit $TAG --notes-file $NOTES
else
    gh release create $TAG $MAC $WIN $LINUX_X64 $LINUX_ARM --target "$REV" --title "Stunt Race FX Builder $VERSION" --notes-file $NOTES
fi
rm -f $NOTES
gh release view $TAG --json url -q .url
