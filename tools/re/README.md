# Disassembly tools for SIMCITY.EXE (no game data in here)

These run on the unpacked EXE images (`sc107.bin`, `sc102.bin`), which `tools/unexepack.py` produces, together with the relocation lists (`sc107.rel`, `sc102.rel`), which `relocs.py` produces. Keep those images in a gitignored scratch folder. They are game code and must not be committed.

Requirements: `pip install capstone`

| script | what it does |
|---|---|
| relocs.py | extracts the EXEPACK relocation table to `sc<ver>.rel` |
| scdis.py [ver] | disassembles every segment into `lst<ver>/seg_XXXX.asm`, using cfg<ver>.json, names<ver>.json and gnames<ver>.json. It patches the MSC floating-point emulator interrupts (INT 34h–3Dh) back into x87 opcodes, follows far calls and jump tables, and resolves globals reached through `mov es,[slot]`. |
| show.py NAME | prints one function compactly |
| nm.py f seg_off Name … / nm.py g Dxxxx Name … | names functions and globals (then re-run scdis.py) |
| dw.py OFF N [ver] | dumps DGROUP words |
| fp.py | lists the float and double constants that a listing references |
| summ.py | writes a per-function call and string summary |
| fdiff.py [seg …] | matches v1.07 functions to their v1.02 counterparts and prints the differences |
| unpack110_emu.py N PSPSEG SIMCITY.EXE | unpacks v1.10, whose EXE is wrapped in a crack loader: emulates it up to the C startup and writes `mem_<PSPSEG>.bin`. Run it twice (e.g. PSP segment 1000 and 2000) and compare: words that differ by 0x1000 are relocations. Needs `pip install unicorn`. The dump is game code: keep it out of git. |

cfg fields: `ds` is the DGROUP segment, `fseg` the far BSS segment, `mseg` the message segment, `segtab` the DS range of the segment slots, `dataseg` the data-only segments to skip, and `datastart` the file offset where code ends.
