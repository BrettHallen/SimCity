# SimCity (DOS) sound bank

## Summary

* **One sound bank feeds every output device.** It holds 8 digital sound effects stored as **4-bit PCM at about 5.5 kHz**.
* **Best quality is the 4-bit data itself.** That is what the **Tandy digital sound** chip and the **COVOX Sound Master** play. The **PC speaker** is a 1-bit reduction of the same data, so it is the worst. No device gets better source material than the 4-bit samples in the file.
* **v1.02 and v1.07 have identical audio except for sound 2,** which was replaced (see below). v1.07 also stores the file LZSS-compressed (`SOUNDDAT.PSF`), where v1.02 stores it raw (`SOUNDDAT.V4`). The samples inside are the same format.
* **For the remake:** use the 4-bit data, scaled to 8-bit, at 5563 Hz. `tools/simcity_assets.py` writes these as WAV files. SDL3 can resample them to the device rate. A light low-pass filter on playback will soften the 4-bit hiss if you want a cleaner sound than the originals had.

## File layout

`SOUNDDAT.V4` (v1.02, raw) or `SOUNDDAT.PSF` (v1.07, LZSS; decompress first):

```
u16le  total           bytes that follow (26,000 in v1.02, 24,374 in v1.07). The EXE rejects > 30,000
repeat up to 8 times:
  u16le  length        bytes of this sound. The EXE rejects >= 15,000 ("Sound file corrupt/SAMPLE TOO LONG")
  length bytes         4-bit unsigned PCM, 2 samples per byte, HIGH nibble first, 8 = silence
```

The loader is in `SIMCITY.EXE` (v1.07 unpacked offset 0x18471). It reads the total, then each length and its data, and keeps 8 pointer/length slots. Playing sound `n` is a far call with `n` (0 to 7) pushed.

The nibble order comes from the Tandy/COVOX conversion routine (`byte & 0xF0`, then `byte << 4`). It is confirmed by the data: high-nibble-first gives a much smoother waveform for every sound.

## How each device plays it (from the v1.07 code)

| Device (`/S` switch) | What the EXE does | Effective quality |
|---|---|---|
| **COVOX Sound Master** (`/SM`) | Expands each nibble to an 8-bit sample (`n << 4`) and DMA-plays it through the bundled Covox library (rate register set to 20, units not yet worked out). | **4-bit PCM, best** |
| **Tandy digital** (`/ST`) | Same expansion, then `INT 1Ah AH=83h` with `AL=7` (full volume) and `DX=0x300` (rate divisor 768 on the 3.58 MHz sound clock, about 4.66 kHz). | **4-bit PCM**, but plays about 16% slower and lower in pitch than the speaker version |
| **IBM PC speaker** (`/SI`) | Reduces each nibble to 1 bit (`n >= 8`), packs 4 bytes into 1, then bit-bangs port 61h in a loop timed by PIT channel 2 (count 256 down to 40, i.e. 216 ticks ≈ 5,524 Hz). | **1-bit**, a harsh, buzzy approximation |
| None (`/SN`) | No sound. | |

**Sample rate.** The PC speaker loop runs at about 5,524 Hz. That is within 1% of 5,563 Hz, a quarter of the Macintosh's 22,254 Hz sound rate, which is almost certainly where these samples came from (the city files are Mac files too). The exporter uses **5,563 Hz**. The Tandy BIOS path is noticeably slower (about 4.66 kHz by the 3.58 MHz reading of `DX`, about 4.77 kHz by the "273 ns units" wording in Ralf Brown's list), so Tandy owners heard the sounds slightly lower and longer.

## The 8 sounds

| # | Bytes (v1.07) | Length | Probable identity | Evidence |
|---|---|---|---|---|
| 0 | 5,632 | 2.02 s | **traffic horns** | played right after message 41 ("Heavy traffic reported"); the waveform is bursts of tone |
| 1 | 4,352 | 1.56 s | **explosion / crash** | played with the crash disaster messages (e.g. message 27, helicopter crash); decaying noise |
| 2 | 3,750 (v1.02: 5,376) | 1.35 s (v1.02: 1.93 s) | **monster** (likely) | the only sound changed in v1.07, the same release that redrew the monster sprite; v1.07's version is a strong tonal growl |
| 3 | 6,720 | 2.42 s | **police siren** (starting) | identified by ear (Brett); longest sound |
| 4 | 2,560 | 0.92 s | **ship horn** | confirmed by ear (Brett); played only from an 8-direction sprite-movement routine, at most once per 1,200 ticks, which matches Micropolis's ship sprite sounding its horn |
| 5 | 192 | 0.07 s | **click** (button-press acknowledgement) | confirmed by ear (Brett); played from one place in the tool/map-editing code |
| 6 | 384 | 0.14 s | **double click** | confirmed by ear (Brett); no direct `play(6)` call found, so the game probably picks it through a variable |
| 7 | 768 | 0.28 s | **error buzz** ("derrrrr") | heard as a buzzy beep (Brett). The tool code plays it when a build fails and then returns message 33, "Insufficient funds to build that". It is also played in two other tool failure branches |

All 8 sounds are now named (`SOUND_NAMES` in `tools/simcity_assets.py`). Several sounds end with a `0` sample, which makes a small click at the very end. That's in the original data.

## v1.02 vs v1.07

| | v1.02 | v1.07 |
|---|---|---|
| File | `SOUNDDAT.V4`, raw, 26,002 bytes | `SOUNDDAT.PSF`, LZSS, 17,819 bytes (24,376 unpacked) |
| Sounds 0, 1, 3 to 7 | identical (byte for byte) | identical |
| Sound 2 | 5,376 bytes, 1.93 s, low and noisy | 3,750 bytes, 1.35 s, loud and tonal |

## Exported files

`python3 tools/simcity_assets.py <DISK1.IMA or folder> <out>` now also writes:

* `sounds/sound_N[_name].wav`: 8-bit mono 5,563 Hz, nibble `n` mapped to `n * 17` (0 to 255). This is the full-quality source, what COVOX/Tandy owners heard.
* `sounds/pc_speaker/sound_N[_name].wav`: the same sound thresholded to 1 bit, exactly the bit stream the EXE sends to the speaker. Useful as an authentic "PC speaker" option.
* `sounds/sounds.json`: lengths and the sample rate.
