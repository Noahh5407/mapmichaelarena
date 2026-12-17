# Map Michael Arena for Nintendo 3DS

## Get the .cia and .3dsx files

**Online (nothing to install)**
1. Make a new GitHub repository and upload everything in this folder, including the hidden `.github` folder.
2. Open the **Actions** tab and wait for "Build 3DS" to finish (or press "Run workflow").
3. Download `map-michael-arena` from the bottom of that run and unzip it.

**On your own computer**
Install devkitPro (https://devkitpro.org/wiki/Getting_Started) with the `3ds-dev` group, then run `make` here (`make cia` also needs `makerom` and `bannertool`).

## Your own music
Put your song next to this README, named `music.mp3` (or `.ogg`, `.m4a`, `.wav`), and upload it. The online build converts it and loops it. The project currently includes your track (`romfs/music.wav`).
Building on your own computer: replace `romfs/music.wav` with a 16-bit PCM WAV instead.

## Play it
- **Install the .cia:** on a 3DS with custom firmware, copy it to the SD card and install it with FBI.
- **No sound?** Dump the DSP firmware once: open the Rosalina menu (L + Down + SELECT), Miscellaneous options, Dump DSP firmware.
- **Or run the .3dsx:** needs the Homebrew Launcher (see https://3ds.hacks.guide). Copy the `.3dsx` to the `3ds` folder on the SD card.
- **Emulator:** open the `.3dsx` in Azahar.

## Controls
| Action | Button |
|---|---|
| Move / duck | Circle Pad or D-Pad |
| Jump | B or Up |
| Punch / Kick / Special | Y / A / X |
| Block | L or R |
| Character select / Main menu | SELECT / START |
| Quit | START on the title screen |

Menus work with the buttons or the touch screen.
