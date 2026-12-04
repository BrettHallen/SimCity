# SimCity for the ZX Spectrum Next: prototype

Shows the 8 scenario maps with the original 256-colour tiles, and scrolls them. Read [FEASIBILITY.md](FEASIBILITY.md) for what works and what is unknown.

Build (needs Python 3 and `pip3 install zxbasic`): `./build.sh [path/to/SimCity_Combined]`. The default is `../Original_IBM/SimCity_Combined`.

This writes `build/sd/SIMCITY/`, which holds everything the Next needs. **Copy the whole `SIMCITY` folder to the SD card**, open it in the NextZXOS Browser and run `SIMCITY.NEX`. For now the NEX is the only file, with the tiles, palette and maps inside it. Any data files added later will go in the same folder.

**The folder contains your game's art and maps, so keep it private.** `build/` is git-ignored.

Keys: Q A O P scroll, 1 to 8 pick a scenario.

Check (needs clang and Pillow): `python3 test/check.py`. It runs the NEX in a small model of the Next and compares the screen with one drawn in Python. The screenshots are in `build/shots/`.
