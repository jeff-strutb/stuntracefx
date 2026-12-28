# The downloads

What is on the repository's Releases page: the finished game (`native/stuntracefx` on nativeshvc) for each system, with
none of the cartridge's data in it. The first time it is started it asks for the player's own ROM and makes its data from
it. No program is made on the player's machine, and the game starts no other program.

| download | for |
|---|---|
| `…-macOS.zip` | `Stunt Race FX.app`, Apple silicon and Intel, macOS 12 or later; signed with a Developer ID and notarized |
| `…-Windows.zip` | a folder with `Stunt Race FX.exe`, x64, Windows 10 or later, Direct3D 12 or 11; unsigned |
| `…-Linux-x86_64.tar.gz` | a folder with the program `Stunt Race FX`, glibc 2.35 or later, Vulkan; the Steam Deck too |
| `…-Linux-arm64.tar.gz` | the same for 64-bit ARM |
| `…-iOS.ipa` | iPhone and iPad, iOS 15 or later; unsigned, for the player to sign |
| `…-Android-arm64.apk` | nearly every phone and tablet, Android 8 or later with Vulkan |
| `…-Android-x86_64.apk` | the same for a 64-bit Intel or AMD processor |

## The first launch

1. The ROM: the No-Intro dump of Stunt Race FX (USA) (Rev 1), `.sfc` (a `.smc` with a copier's 512-byte header is taken
   without it), MD5 `128b316a74caf17fdc216b3ab46d4a9a`. The MD5 expected is shown beside the file's own, and it goes on
   only when they match.
2. The data is made, in a moment, inside the game's own process.
3. It says that the ROM can be archived or removed, and Play starts the game.

Every later start only checks the data, by its MD5. Damaged data, or a new version that wants it in another form, is made
again from the ROM kept in the data folder, with nothing asked. The stamp that says the data is whole is written last.

| | the data | records and settings |
|---|---|---|
| Windows, Linux | `data` beside the game; where that cannot be written, `%LOCALAPPDATA%\Stunt Race FX`, `~/.local/share/Stunt Race FX` | `save` beside the game; where that cannot be written, `%APPDATA%\stunt-race-fx`, `~/.local/share/stunt-race-fx` |
| macOS | `~/Library/Application Support/Stunt Race FX` | `stunt-race-fx-save` beside the app; where that cannot be written, `~/Library/Application Support/stunt-race-fx` |
| iPhone, iPad, Android | in the app's own storage, not in backups | in the app's own storage |

A new version unpacked over the old one, or an app put in place of the old one, finds both. A copy in another place takes
them from the one played last the first time it is started, if that is still there: where that is stands in two notes,
`data-folder.txt` and `save-folder.txt`, in the player's own folder of the system. Saves from before 1.3 are looked for
where the Builder put its games by itself, and in the system's folder.

How it works: `native/setup/setup.h`.

## Making them

| path | what |
|---|---|
| `VERSION` | the version of the game |
| `ENGINE` | the commit of nativeshvc it is built on, 6.36 or later |
| `build.sh` | builds the downloads into `build/release/dist/` |
| `android.sh` | packages one Android build |
| `linux/` | the Linux builds: `build-linux.sh` (run on a Linux machine by `build.sh`, over ssh), `sysroot.py` and `toolchain.cmake` (Ubuntu 22.04's C library) |
| `macos-Info.plist`, `ios-Info.plist` | what the two apps say about themselves |
| `android_key.sh` | makes the key of the Android releases, once |
| `publish.sh` | builds and publishes them as a GitHub release |
| `check_payload.py` | proves that they hold none of the cartridge's data |
| `check_starts.py` | proves that nothing in them can start another program |

```sh
release/build.sh                 # all, from HEAD; or name some: macos windows linux ios android
release/publish.sh --dry-run     # the release notes and the files, nothing published
release/publish.sh               # tag vVERSION at HEAD (already pushed) and publish
```

It runs on a Mac and builds from a commit (`REV`, default HEAD), never from the files being worked on. The head of
`build.sh` says what it needs, your own ROM among it.

Two things are asked of whoever publishes:
- **Notarization.** Xcode signed in to the team's account (Settings, Accounts), and `NOTARIZE=1`, which `publish.sh` sets
  by itself. `build.sh` sends the app through Xcode, so no password is kept for it.
- **The Android key.** Once: `release/android_key.sh`, which asks for a password, makes `~/srfx-android.keystore` and
  keeps the password in the keychain. Keep a copy of both somewhere else: an app is updated only by one with the same
  key. Neither belongs in the repository.

Without them the files are made all the same, `dist/NOT-READY` says what is missing, and `publish.sh` does not publish
them.

## Without a hand on it

`--rom FILE` names the ROM beforehand, and `--go` (or the engine's `--headless`) sets up without a window and goes on to
play. `SRFX_DATADIR` is another place for the data and `PORT_SAVEDIR` for the saves. `SRFX_SNAPSHOT=1` makes the first
launch's window go on by itself; on the Mac it is a folder's name, which gets a picture of each page, and no window is
shown.
