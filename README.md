# Infinity Blade II for PS Vita

An unofficial fan port of the iOS version of **Infinity Blade II (1.3.5)** to the PS Vita / PS TV. PS Vita port by rodi.

![Infinity Blade II's LiveArea on the PS Vita](images/livearea.png)

The port is an iOS loader: it runs the game's own 32-bit code, from the player's IPA, on the Vita and supplies everything it expects from iOS (the Objective-C runtime, UIKit, OpenGL ES, sound, files, touch). **This repository and its releases contain no game code and no game data**: players use the IPA from their own copy of the game. The bubble, the LiveArea, its manual and the trophies use the game's own art, (c) Epic Games.

What the port has:

- Nothing to convert: copy the IPA to the Vita and the game unpacks it by itself.
- The game's own files, unchanged, with its original textures.
- Up to 60 frames a second with 2x MSAA at the Vita's own 960 x 544, with no overclock.
- Buttons and sticks for everything in the game, menus included, and touch as on the phone.
- The game's tips and tutorials show the Vita's buttons, in all 13 of its languages. The game follows the Vita's language.
- 49 trophies and a Platinum, from the game's own achievements.
- A LiveArea with a nine-page manual (the book icon).
- It updates itself: it finds new versions on GitHub, asks, and installs them.

What is different from the phone version:

- Offline only: ClashMob, adverts, buying gold with real money, Facebook, statistics and links to other games are removed. The whole campaign and its Rebirths work. The port only goes online to check for its own updates.
- ClashMob's two achievements are left out of the trophies, as they need its servers.
- "View Privacy Policy" in the options becomes "Found a bug?", with how to report one.
- Screenshots taken with PS + START carry the game's name in the Photos app.

## Download and install

Get `InfinityBladeII_Vita_v1.0.1.zip` from the [Releases](../../releases) page. Its `README.txt` has the full step-by-step install guide. You need a PS Vita or PS TV with homebrew (3.60 to 3.74), taiHEN and VitaShell. Tested on a PCH-1000 with 3.65. In short:

1. Copy the newest `kubridge.skprx`, from [bythos14's page](https://github.com/bythos14/kubridge/releases), to `ur0:tai/`, add `ur0:tai/kubridge.skprx` under `*KERNEL` in `ur0:tai/config.txt` and restart the Vita.
2. Have `libshacccg.suprx` in `ur0:data/` (the ShaRKBR33D app puts it there).
3. For the trophies, install Rinnegatamante's NoTrpDrm plugin (`NoTrpDrm.suprx`, under `*main` in your taiHEN `config.txt`). Without it the game plays the same, with no trophies.
4. Copy `InfinityBladeII.vpk` to `ux0:VPK/` on the Vita, then in VitaShell go to `ux0:VPK/`, highlight the file, press X and choose Yes to install.
5. Put your own copy of Infinity Blade II **1.3.5** for iOS (build 9714.140, `com.chairentertainment.IB2`, a decrypted IPA) on the Vita, one of two ways:
   - **On a computer (quicker):** rename a copy of the IPA from `.ipa` to `.zip`, unzip it and copy the whole `Payload` folder to `ux0:data/InfinityBladeII/`. It needs about 1.4 GB free on the memory card.
   - **On the Vita (one file to copy):** copy the IPA as it is to `ux0:data/InfinityBladeII/`; its file name doesn't matter. The game unpacks it the first time it starts, which takes about 6 minutes. It needs about 2.4 GB free.
6. Start the game. If you copied the IPA, a progress bar shows while it unpacks; if you close it, it carries on from there the next time. When it says "Installation complete", you can delete the IPA and get 1 GB back. The first time, the black loading screen after the intro lasts about a minute, as the game prepares its shaders; after that it is much shorter.

The manual and the trophies are inside `InfinityBladeII.vpk`: there is nothing else to download.

### Controls

| Button | Action |
| --- | --- |
| Left stick | Slashes. Pushed against the enemy's blow, it parries. After you call magic, it draws the spell's symbol. In menus, it moves the highlight |
| Right stick | Looks around |
| L / R | Dodge left and right, or block to that side with a heavy weapon. In the inventory and the store, change the kind of item. R fast-forwards a cutscene |
| X | Hold to block, or to duck with dual weapons. Press to stab a weak spot, to push back when the weapons lock, and to choose a path or pick up treasure between fights. In menus, presses the highlighted button |
| Square | Super attack. Between fights, drinks a health potion when one is offered |
| Triangle | Magic. Before a fight, shows and hides what is known about the enemy |
| O | Back, in menus |
| D-pad | Moves the highlight in menus |
| START | Pauses and carries on. Starts a Rebirth |
| Touch screen | Works everywhere, as on the phone |

On a Vita set to O for OK, X and O swap in menus.

### Known limits in 1.0.1

- Loading screens are long, up to about 13 seconds.

### Updates

When the game starts and the Vita is on Wi-Fi, it checks for a newer version and asks before installing it. Saves are kept. Without Wi-Fi nothing happens.

A running app cannot install a new version of itself, so a tiny second app, "Infinity Blade II Updater" (`IBUPDATE2`, inside the VPK), installs it and starts the game again. The game then removes it.

### Saves and the log

Progress is saved in `ux0:data/InfinityBladeII/Documents/` and the options in `ux0:data/InfinityBladeII/Library/`. The port writes what it is doing to `ux0:data/InfinityBladeII/log.txt` (`log_prev.txt` is the start before); please include both when you report a bug.

## Building from source

You need [VitaSDK](https://vitasdk.org) in its softfp version (`sdk-vita_softfp-snapshot` in [vitasdk/autobuilds](https://github.com/vitasdk/autobuilds/releases)), as the game's code is softfp, and `InfinityBladeII_Vita_v1.0.1_relink.zip` from the [Releases](../../releases) page, unpacked. It has the iOS loader as a library (its source is not published), the other libraries the port links and vitaGL's source.

```
export VITASDK=$HOME/vitasdk
export PATH=$VITASDK/bin:$PATH
mkdir build && cd build
cmake -DIOSLOADER_DIR=$HOME/InfinityBladeII_Vita_v1.0.1_relink ..
make
```

The result is `build/InfinityBladeII.vpk`, without the trophies and the manual, whose pictures are only in the release.

With the Vita's IP set once (`cmake -DVITA_IP=<the IP VitaShell shows> ..`, with VitaShell's FTP on), `make send` puts a new build on the Vita and `make log` brings the log and any new screenshots back into `build/`.

### Allowing a changed 1.3.5 IPA

The loader compares the game executable's CRC32 with the one in `rebase_1.3.5.bin`, both when unpacking the IPA and before applying the rebase. To build the port so that a 1.3.5 IPA whose code was changed (for example one decrypted or re-signed by another tool) is accepted, patch the relink kit's loader and relink:

```
python3 tools/patch_iosloader.py $HOME/InfinityBladeII_Vita_v1.0.1_relink/lib/libiosloader.a
sh $HOME/InfinityBladeII_Vita_v1.0.1_relink/relink.sh
```

Then replace `eboot.bin` in the release VPK with the relink kit's `out/eboot.bin` (the VPK is a ZIP; its other files keep the trophies and the manual). Only the two CRC checks are skipped: the rebase table still has to match the executable.

Do not pass `SOFTFP_ABI=1` to the relink kit's make: the softfp VitaSDK already converts float arguments for the GPU (`__vita_softfp_target_sceGxmSetViewport`), and vitaGL's `HAVE_SOFTFP_ABI` wrapper would then convert `sceGxmSetViewport`'s arguments a second time. The eboot still links and runs, but nothing is drawn (the screen stays on the loader's start-up picture).

### Publishing a new version

1. Raise `PORT_VERSION` in `src/config.h` and `VITA_VERSION` in `CMakeLists.txt` (`"1.0.1"` and `"01.01"`, ...) and update the start-up screen's credit (`game_art/credit.png`).
2. Build, then copy `build/InfinityBladeII.vpk` to `release/InfinityBladeII.vpk`.
3. Commit, tag it (`v1.0.1`, `v1.1`, ...) and publish a GitHub release with that tag, the release zip and the relink kit. Don't mark it as a pre-release: the auto-updater doesn't see those.

The auto-updater reads the latest release's tag and downloads `release/InfinityBladeII.vpk` at that tag through api.github.com (the Vita cannot make secure connections to GitHub's release file servers).

## How it works

| File | What it does |
| --- | --- |
| `src/main.c` | The port's settings for the loader: files, frame rate, buttons, what is left out, and the changes to the game's menus |
| `src/controls.c`, `src/touch.c` | The buttons and sticks, on the game's own touch zones |
| `src/menus.c` | The highlight and the buttons in the game's menus, and START on the Rebirth screen |
| `src/tutorial_texts.h`, `src/button_letters.h`, `game_art/button_letters/` | The tips with the Vita's buttons, in every language |
| `src/achievements.c` | The game's achievements as PS Vita trophies |
| `src/updater.c`, `src/update_util.c`, `src/update_certs.h` | The auto-updater: checks GitHub, asks, downloads and prepares a new version |
| `src/updater_helper.c`, `src/update_promoter.h` | The "Infinity Blade II Updater" app that installs it and starts the game again |
| `src/render_thread.c` | The game's own drawing thread, switched on |
| `src/ue3.c` | Reads the game's Unreal Engine 3 objects |
| `rebase/rebase_1.3.5.bin` | Where the 1.3.5 code holds addresses, so the loader can move it |

## Legal notice

This is an unofficial, non-commercial fan project. It is not made, endorsed, sponsored or approved by Epic Games, Chair Entertainment or Sony Interactive Entertainment, and is not affiliated with them in any way.

"Infinity Blade II" and all related names, characters, artwork, music and other content are the property of Epic Games, Inc. "PlayStation" and "PS Vita" are trademarks of Sony Interactive Entertainment. All trademarks belong to their respective owners and are used only to describe what this software works with.

No game code and no game data are included. The bubble, the LiveArea, its manual and the trophies use the game's own art, (c) Epic Games. To use the port you must supply the game's IPA yourself, from a copy of the game you are legally entitled to use. Do not open issues asking for game files, and do not share them.

The software is free and must not be sold. It is provided "as is", without warranty of any kind; use it at your own risk.

If you are a rights holder and have a concern about this project, please open an issue or contact the author and it will be dealt with promptly, including removal if you ask.

## Credits and licences

- PS Vita port: rodi - Instagram `@rodingley`, Discord `rodingley`
- Support rodi's work on [Ko-fi](https://ko-fi.com/N0Q52CZPS1).
- Infinity Blade II (c) Epic Games, Inc. All rights reserved. Made by Chair Entertainment.
- iOS loader: (c) 2026 rodi (`licenses/iOSLoader.txt`)
- [vitaGL](https://github.com/Rinnegatamante/vitaGL) and [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) by Rinnegatamante (GNU LGPL v3); vitaGL holds code under other licences too, listed in `licenses/vitaGL-parts.txt`
- [SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) by bythos14 (GNU LGPL v2.1)
- [pthread-embedded](https://github.com/vitasdk/pthread-embedded) by Ross Johnson and others (GNU LGPL v2.1)
- [math-neon](https://github.com/Rinnegatamante/math-neon) by Lachlan Tychsen-Smith (MIT licence)
- [dr_mp3](https://github.com/mackron/dr_libs) by David Reid (public domain or MIT-0), based on minimp3 by lieff (CC0)
- [tiny-AES-c](https://github.com/kokke/tiny-AES-c) by kokke (public domain, Unlicense)
- zlib by Jean-loup Gailly and Mark Adler (zlib licence)
- taiHEN's and VitaSDK's libraries (MIT licence), newlib (`licenses/newlib.txt`) and GCC's libraries (GNU GPL v3 with the GCC Runtime Library Exception)
- kubridge by TheOfficialFloW and bythos14 (plugin, installed separately)
- [NoTrpDrm](https://github.com/Rinnegatamante/NoTrpDrm) by Rinnegatamante (plugin, installed separately, for trophies)

vitaGL, vitaShaRK, SceShaccCgExt and pthread-embedded can be changed and the port linked again with them: `InfinityBladeII_Vita_v1.0.1_relink.zip`, beside each release, has the sources, the iOS loader as a library and the steps. The full licence texts are in `licenses/`.

The port's own code is released under the MIT licence (`LICENSE`).
