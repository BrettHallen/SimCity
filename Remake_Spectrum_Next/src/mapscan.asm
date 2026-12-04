; MapScan and everything it calls (Remake_SDL3/src/sim.c, zone.c, traffic.c, disaster.c and the sprite starters),
; checked against the C by test/mapcheck.py.  Slots: 0-1 overlays, 2-4 the map, 7 power (page 73).
; Buildings are taken to lie wholly inside the map, as the game's tools ensure.

D1          EQU 16383           ; 32767 / (n + 1), for Rand(n)
D2          EQU 10922
D3          EQU 8191
D5          EQU 5461
D7          EQU 4095
D8          EQU 3640
D10         EQU 2978
D12         EQU 2520
D20         EQU 1560
D35         EQU 910

; ------------------------------------------------ random numbers: a ring of 6 words (oldest first) and their sum
rand16:     push de
            ld hl, (rn_ptr)
            ld e, (hl)
            inc hl
            ld d, (hl)              ; DE = the oldest
            push hl
            ld hl, (rn_sum)
            push hl                 ; the new number is the sum
            add hl, hl
            or a
            sbc hl, de
            ld (rn_sum), hl
            pop de                  ; DE = new
            pop hl
            ld (hl), d
            dec hl
            ld (hl), e
            inc hl
            inc hl
            ld a, l
            cp rn_end & 255
            jp nz, rn_ok
            ld hl, rn_ring
rn_ok:      ld (rn_ptr), hl
            ex de, hl               ; HL = the number
            pop de
            ret
srand16:    push de
            ld hl, (sn_ptr)
            ld e, (hl)
            inc hl
            ld d, (hl)
            push hl
            ld hl, (sn_sum)
            push hl
            add hl, hl
            or a
            sbc hl, de
            ld (sn_sum), hl
            pop de
            pop hl
            ld (hl), d
            dec hl
            ld (hl), e
            inc hl
            inc hl
            ld a, l
            cp sn_end & 255
            jp nz, sn_ok
            ld hl, sn_ring
sn_ok:      ld (sn_ptr), hl
            ex de, hl
            pop de
            ret
; DE = 32767 / (n + 1), BC = n: BC = Rand(n) (and A = C)
rand_n:     push hl
            call rand16
rn_div:     res 7, h
            push bc
            ld bc, 0
rn_l:       or a
            sbc hl, de
            jp c, rn_d
            inc bc
            jp rn_l
rn_d:       pop hl                  ; HL = n, the cap
            or a
            sbc hl, bc
            jp nc, rn_fine
            add hl, bc
            ld b, h
            ld c, l
rn_fine:    pop hl
            ld a, c
            ret
srand_n:    push hl
            call srand16
            jp rn_div
; DE = 32767 / (n + 1): Z set if Rand(n) is 0  (HL lost)
rand_0:     call rand16
            res 7, h
            or a
            sbc hl, de
            sbc a, a
            inc a                   ; carry -> 0
            ret
rand3:      push de
            push bc
            ld de, D3
            ld bc, 3
            call rand_n
            pop bc
            pop de
            ret                     ; A = Rand(3)
rand2:      push de
            push bc
            ld de, D2
            ld bc, 2
            call rand_n
            pop bc
            pop de
            ret

; ------------------------------------------------ small helpers
; B = x, C = y: HL = the map cell
cell_bc:    ld d, b
            ld e, 200
            mul d, e
            ld h, 0
            ld l, c
            add hl, hl
            add hl, de
            ld de, MAPBASE
            add hl, de
            ret
in_map:     ld a, b                 ; carry if (B, C) is on the map
            cp 120
            ret nc
            ld a, c
            cp 100
            ret
get_xy:     ld a, (smx)
            ld b, a
            ld a, (smy)
            ld c, a
            ret
; DE = the tile number at HL; HL kept
tile_hl:    ld e, (hl)
            inc hl
            ld a, (hl)
            dec hl
            and 3
            ld d, a
            ret
; DE -> (HL)
put_hl:     ld (hl), e
            inc hl
            ld (hl), d
            dec hl
            ret
; HL = the place in a 60x50 overlay at HL for SMapX, SMapY
half:       ld a, (smx)
            srl a
            ld d, a
            ld e, 50
            mul d, e
            add hl, de
            ld a, (smy)
            srl a
            ld e, a
            ld d, 0
            add hl, de
            ret
; HL = the place in a 15x13 word map at HL for SMapX, SMapY
eighth:     ld a, (smx)
            ld d, a
            ld a, (smy)
eighth_da:  srl d
            srl d
            srl d
            ld e, 26
            mul d, e
            add hl, de
            srl a
            srl a
            srl a
            add a, a
            ld e, a
            ld d, 0
            add hl, de
            ret
; DE added to RateOGMem here (four times IncROG's amount)
inc_rog:    push de
            ld hl, rate_og
            call eighth
            pop de
add_hl_de:  ld a, (hl)
            add a, e
            ld (hl), a
            inc hl
            ld a, (hl)
            adc a, d
            ld (hl), a
            ret
inc_word:   inc (hl)                ; the word at HL + 1
            ret nz
            inc hl
            inc (hl)
            ret
; is tile CChr9 powered? A = 1 or 0, Z accordingly (SMapX, SMapY; CChr9 for the power plants)
test_cur:   ld hl, (cchr9)
            ld a, h
            cp 3
            jp nz, tc_1
            ld a, l
            cp 816 - 768
            jp z, tc_yes
tc_1:       ld a, h
            cp 2
            jp nz, tc_2
            ld a, l
            cp 750 - 512
            jp z, tc_yes
tc_2:       ld a, (smy)
            ld l, a
            ld h, 0
            add hl, hl
            add hl, hl
            add hl, hl
            add hl, hl
            ld a, (smx)
            ld c, a
            srl a
            srl a
            srl a
            or l
            ld l, a
            ld de, POWERMAP
            add hl, de
            ld a, c
            and 7
            ld b, a
            ld a, (hl)
            jp z, tc_got
tc_sh:      rrca
            djnz tc_sh
tc_got:     and 1
            ret
tc_yes:     ld a, 1
            or a
            ret
; B = x, C = y: A = 80h if powered, by the original's x mod 15 (TestPowerBit); all else kept
test_pb:    push hl
            push de
            push bc
            ld l, c
            ld h, 0
            add hl, hl
            add hl, hl
            add hl, hl
            add hl, hl
            ld a, b
            rrca
            rrca
            rrca
            and $0E
            or l
            ld l, a
            ld a, b
tp_m:       cp 15
            jp c, tp_m2
            sub 15
            jp tp_m
tp_m2:      ld b, a
            and 8
            jp z, tp_lo
            inc l
tp_lo:      ld de, POWERMAP
            add hl, de
            ld a, b
            and 7
            ld b, a
            ld a, (hl)
            jp z, tp_got
tp_sh:      rrca
            djnz tp_sh
tp_got:     rrca
            and $80
            pop bc
            pop de
            pop hl
            ret

; ------------------------------------------------ MapScan
map_scan:   nextreg $50, SIM_PAGE
            nextreg $51, SIM_PAGE + 1
            nextreg $57, SIM_PAGE + 3
            ld hl, 0
            ld (zone_cnt), hl
            ld (pwrd_cnt), hl
            ld hl, MAPBASE
            xor a
            ld (smx), a
            ld (scan_x), a
ms_col:     ld b, 0
ms_cell:    ld e, (hl)
            inc hl
            ld a, (hl)
            ld d, a
            or e
            jp nz, ms_any
            inc hl
ms_next:    inc b
            ld a, b
            cp 100
            jp nz, ms_cell
            ld a, (scan_x)
            inc a
            ld (scan_x), a
            cp 120
            jp nz, ms_col
            ret
ms_any:     bit 6, d
            jp z, ms_nc             ; conductors: their power bit, by the tile before if it is a power plant (as the original)
            push hl
            push bc
            push de
            ld a, b
            ld (smy), a
            ld a, (scan_x)
            ld (smx), a
            call test_cur
            pop de
            pop bc
            pop hl
            ld a, d
            jp z, ms_off
            or $80
            jp ms_pw
ms_off:     and $7F
ms_pw:      ld (hl), a
ms_nc:      ld a, d
            and 3
            ld c, a                 ; CE = the tile (D still the flags)
            ld a, e
            ld (cchr9), a
            ld a, c
            ld (cchr9 + 1), a
            or a
            jp nz, ms_big
            ld a, e
            cp 48
            jp nc, ms_big
            inc hl
            jp ms_next
ms_big:     ld (cchr), de
            dec hl
            ld (mp), hl
            ld a, b
            ld (smy), a
            ld (scan_y), a
            ld a, (scan_x)
            ld (smx), a
            ld a, c
            or a
            jp nz, ms_hi
            ld a, e
            cp 64
            jp c, ms_low
            cp 208
            jp c, ms_road
ms_hi:      bit 2, d                ; ZONEBIT
            jp nz, ms_zone
            ld a, c
            or a
            jp nz, ms_860
            ld a, e
            cp 224
            jp c, ms_back
            cp 240
            jp nc, ms_back
            call do_rail
            jp ms_back
ms_860:     cp 3
            jp nz, ms_back
            ld a, e
            cp 860 - 768
            jp c, ms_back
            cp 868 - 768
            jp nc, ms_back
            call put_rubble
            jp ms_back
ms_road:    call do_road
            jp ms_back
ms_zone:    call do_zone
            jp ms_back
ms_low:     cp 56
            jp c, ms_wet
            ld hl, fire_cnt
            call inc_word
            call rand16
            ld a, l
            and 3
            call z, do_fire
            jp ms_back
ms_wet:     cp 52
            jp nc, ms_rad
            call do_flood
            jp ms_back
ms_rad:     ld de, 8                ; Rand(4000)
            call rand_0
            jp nz, ms_back
            ld hl, (mp)
            ld (hl), 0
            inc hl
            ld (hl), 0
ms_back:    ld hl, (mp)
            inc hl
            inc hl
            ld a, (scan_y)
            ld b, a
            jp ms_next

; ------------------------------------------------ rubble, river
put_rubble: call rand3
            add a, 44
            ld e, a
            ld d, $10
            ld hl, (mp)
            jp put_hl
put_river:  ld hl, (mp)
            ld de, 2
            jp put_hl

; ------------------------------------------------ roads and rails
; Z clear and carry clear: nothing; A = 1 if this tile decays now. C = the mask of the second random number
decay:      ld hl, (road_effect)
            ld de, 30
            call less
            jp nc, dc_no
            call rand16
            ld a, h
            and 1
            or l
            jp nz, dc_no
            ld a, (cchr + 1)
            bit 6, a
            jp nz, dc_no
            call rand16
            ld a, l
            and c
            ld e, a
            ld d, 0
            ld hl, (road_effect)
            call less
            jp nc, dc_no
            ld a, 1
            or a
            ret
dc_no:      xor a
            ret
; carry if HL < DE, signed
less:       ld a, h
            xor $80
            ld h, a
            ld a, d
            xor $80
            ld d, a
            or a
            sbc hl, de
            ret
do_rail:    ld hl, rail_total
            call inc_word
            ld hl, (sp_frame + 2 * 1)
            ld a, h
            or l
            call z, gen_train
            ld c, 31
            call decay
            ret z
            ld a, (cchr9)
            cp 226
            jp c, put_river
            jp put_rubble
do_road:    ld hl, road_total
            call inc_word
            ld c, 63
            call decay
            jp z, rd_keep
            ld a, (cchr9)
            and 15
            cp 2
            jp c, put_river
            cp 15
            jp z, put_river
            jp put_rubble
rd_keep:    ld a, (cchr + 1)
            bit 5, a                ; BURNBIT
            jp nz, rd_burn
            ld hl, (road_total)
            ld de, 4
            add hl, de
            ld (road_total), hl
            call bridge
            ret nz
rd_burn:    ld a, (cchr9)
            ld c, 0                 ; now
            cp 80
            jp c, rd_now
            inc c
            cp 144
            jp c, rd_now
            inc c
            push bc
            ld hl, road_total
            call inc_word
            pop bc
rd_now:     push bc
            ld hl, TRAFFIC
            call half
            ld a, (hl)
            pop bc
            rlca
            rlca
            and 3
            cp 2
            jp c, rd_w
            dec a
rd_w:       cp c
            ret z
            ld c, a                 ; want
            ld hl, rd_den
            ld e, a
            ld d, 0
            add hl, de
            ld a, (cchr9)
            and 15                  ; (tile - 64) mod 16
            add a, (hl)
            ld e, a
            ld a, (cchr + 1)
            and $F4
            ld d, a
            ld a, c
            or a
            jp z, rd_put
            ld a, d
            add a, 8                ; ANIMBIT
            ld d, a
rd_put:     ld hl, (mp)
            jp put_hl
rd_den:     db 64, 80, 144

; A = nonzero (Z clear): the tile was dealt with
bridge:     ld a, (cchr9)
            cp 95
            jp z, br_open
            cp 79
            jp z, br_open
            call boat_dis
            ld de, 300
            or a
            sbc hl, de
            jp c, br_try
            call rand16
            ld a, l
            and 7
            jp nz, br_false
br_try:     call get_xy
            ld a, (cchr9)
            and 1
            jp z, br_h
            ld a, b
            cp 119
            jp nc, br_false
            ld hl, (mp)
            ld de, 200
            add hl, de
            jp br_ch
br_h:       ld a, c
            or a
            jp z, br_false
            ld hl, (mp)
            dec hl
            dec hl
br_ch:      ld a, (hl)
            cp 4
            jp nz, br_false
            inc hl
            ld a, (hl)
            or a
            jp nz, br_false
            call br_table
            ld b, 7
br_l1:      push bc
            call br_cell            ; HL = cell or carry clear if off the map; IX = entry
            jp nc, br_n1
            ld a, (hl)
            cp 4
            jp nz, br_m
            inc hl
            ld a, (hl)
            dec hl
            or a
            jp z, br_do
br_m:       ld a, (hl)              ; m mod 16 = shut mod 16 (signed)
            xor (ix + 4)
            and 15
            jp nz, br_n1
            ld a, (ix + 4)
            and 15
            jp z, br_do
            inc hl
            ld a, (hl)
            dec hl
            rla
            jp c, br_n1
br_do:      ld a, (ix + 2)
            ld (hl), a
            inc hl
            ld a, (ix + 3)
            ld (hl), a
br_n1:      ld de, 6
            add ix, de
            pop bc
            djnz br_l1
            jp br_true
br_open:    call rand16
            ld a, l
            and 3
            jp nz, br_true
            call boat_dis
            ld de, 341
            or a
            sbc hl, de
            jp c, br_true
            ld a, (cchr9)
            cp 95
            ld a, 1
            jp z, br_ov
            xor a
br_ov:      call br_tab2
            ld b, 7
br_l2:      push bc
            call br_cell
            jp nc, br_n2
            ld a, (hl)
            cp (ix + 2)
            jp nz, br_n2
            inc hl
            ld a, (hl)
            cp (ix + 3)
            jp nz, br_n2
            ld a, (ix + 5)
            ld (hl), a
            dec hl
            ld a, (ix + 4)
            ld (hl), a
br_n2:      ld de, 6
            add ix, de
            pop bc
            djnz br_l2
br_true:    ld a, 1
            or a
            ret
br_false:   xor a
            ret
br_table:   ld a, (cchr9)
            and 1
br_tab2:    ld ix, br_hor
            or a
            ret z
            ld ix, br_ver
            ret
br_cell:    call get_xy
            ld a, (ix + 0)
            add a, b
            ld b, a
            ld a, (ix + 1)
            add a, c
            ld c, a
            call in_map
            ret nc
            call cell_bc
            scf
            ret
; dx, dy, open, shut
br_hor:     db 254, 255
            dw 829, 2
            db 2, 255
            dw 831, 2
            db 254, 0
            dw 828, 4160
            db 255, 0
            dw 2, 4160
            db 0, 0
            dw 79, 4160
            db 1, 0
            dw 2, 4160
            db 2, 0
            dw 830, 4160
br_ver:     db 0, 254
            dw 948, 4161
            db 1, 254
            dw 949, 2
            db 0, 255
            dw 2, 4161
            db 0, 0
            dw 95, 4161
            db 0, 1
            dw 2, 4161
            db 0, 2
            dw 950, 4161
            db 1, 2
            dw 951, 2
; HL = |ship x - 16 SMapX| + |ship y - 16 SMapY|
boat_dis:   call get_xy
            push bc
            ld hl, (sp_x + 2 * 4)
            ld a, b
            call bd_one
            pop bc
            push hl
            ld hl, (sp_y + 2 * 4)
            ld a, c
            call bd_one
            pop de
            add hl, de
            ret
bd_one:     ld d, a
            ld e, 16
            mul d, e
            or a
            sbc hl, de
            bit 7, h
            ret z
            ex de, hl
            ld hl, 0
            or a
            sbc hl, de
            ret

; ------------------------------------------------ fire, flood, radiation, meltdown
; B, C = a zone's place, HL = its cell, DE = its word
fire_zone:  push bc
            ld hl, rate_og
            push de
            ld d, b
            ld a, c
            call eighth_da
            ld de, 0 - 20
            call add_hl_de
            pop de
            pop bc
            ld a, d
            and 3
            ld d, a
            ld hl, 692
            or a
            sbc hl, de
            ld a, 3                 ; a side of n + 1: -1 to n - 1
            jp nc, fz_n
            ld a, d
            cp 716 / 256
            jp nz, fz_5
            ld a, e
            cp 716 - 512
            jp nz, fz_5
            ld a, 6
            jp fz_n
fz_5:       ld a, 5
fz_n:       ld (fz_s), a
            dec b
            dec c
            ld d, a
fz_x:       push de
            push bc
            ld a, (fz_s)
            ld e, a
fz_y:       push de
            push bc
            call in_map
            jp nc, fz_skip
            call cell_bc
            call tile_hl
            or a
            jp nz, fz_set
            ld a, e
            cp 64
            jp c, fz_skip
fz_set:     inc hl
            set 4, (hl)             ; BULLBIT
fz_skip:    pop bc
            pop de
            inc c
            dec e
            jp nz, fz_y
            pop bc
            pop de
            inc b
            dec d
            jp nz, fz_x
            ret
fz_s:       db 0

do_fire:    ld ix, df_dirs
            ld b, 4
df_l:       push bc
            ld de, D8
            call rand_0
            jp nz, df_next
            call get_xy
            ld a, b
            add a, (ix + 0)
            ld b, a
            ld a, c
            add a, (ix + 1)
            ld c, a
            call in_map
            jp nc, df_next
            call cell_bc
            ld e, (hl)
            inc hl
            ld d, (hl)
            dec hl
            bit 5, d
            jp z, df_next
            bit 2, d
            jp z, df_burn
            push hl
            push de
            push bc
            call fire_zone
            pop bc
            pop de
            ld a, d
            and 3
            ld d, a
            ld hl, 625
            or a
            sbc hl, de
            call c, make_expl
            pop hl
df_burn:    push hl
            call rand3
            pop hl
            add a, 56
            ld (hl), a
            inc hl
            ld (hl), 8
df_next:    inc ix
            inc ix
            pop bc
            djnz df_l
            ld hl, fire_rate        ; how long it burns
            call eighth
            ld e, (hl)
            inc hl
            ld d, (hl)
            ld a, d
            or e
            ld hl, D10
            jp z, df_rate
            ld hl, D3
            bit 7, d
            jp nz, df_rate
            push de
            ld hl, 100
            or a
            sbc hl, de
            pop de
            ld hl, D1
            jp c, df_rate
            ld a, 20
            cp e
            ld hl, D2
            jp c, df_rate
            ld hl, D3
df_rate:    ex de, hl
            call rand_0
            ret nz
            jp put_rubble
df_dirs:    db 255, 0, 0, 255, 1, 0, 0, 1
; explosion sprite at tile (B, C)
make_expl:  ld hl, 1
            ld (sp_frame + 2 * 7), hl
            ld d, b
            ld e, 16
            mul d, e
            ld (sp_x + 2 * 7), de
            ld d, c
            ld e, 16
            mul d, e
            ld (sp_y + 2 * 7), de
            ret

do_flood:   ld hl, (flood_cnt)
            ld a, h
            or l
            jp nz, fl_on
            call rand16
            ld a, l
            and 7
            ret nz
            ld hl, (mp)
            ld de, 0
            jp put_hl
fl_on:      dec hl
            ld (flood_cnt), hl
            ld ix, fl_dirs
            ld b, 4
fl_l:       push bc
            call rand16
            ld a, l
            and 7
            jp nz, fl_next
            call get_xy
            ld a, b
            add a, (ix + 0)
            ld b, a
            ld a, c
            add a, (ix + 1)
            ld c, a
            call in_map
            jp nc, fl_next
            call cell_bc
            ld e, (hl)
            inc hl
            ld d, (hl)
            dec hl
            bit 5, d
            jp nz, fl_go
            ld a, d
            or e
            jp z, fl_go
            ld a, d
            and 3
            jp nz, fl_next
            ld a, e
            cp 43
            jp c, fl_next
            cp 48
            jp nc, fl_next
fl_go:      push hl
            bit 2, d
            call nz, fire_zone
            call rand3
            pop hl
            add a, 48
            ld (hl), a
            inc hl
            ld (hl), 8
fl_next:    inc ix
            inc ix
            pop bc
            djnz fl_l
            ret
fl_dirs:    db 0, 255, 1, 0, 0, 1, 255, 0

meltdown:   call get_xy
            ld hl, 1
            ld (sp_frame + 2 * 7), hl
            ld a, b
            ld (crash_x), a
            ld a, c
            ld (crash_y), a
            ld d, b
            ld e, 16
            mul d, e
            ld hl, 0 - 48
            add hl, de
            ld (sp_x + 2 * 7), hl
            ld d, c
            ld e, 16
            mul d, e
            ld (sp_y + 2 * 7), de
            ld hl, 0 - 43
            ld (msg_port), hl
            dec b
            dec c
            ld d, 4
md_x:       push de
            push bc
            ld e, 4
md_y:       push de
            push bc
            call rand3
            pop bc
            push bc
            push af
            call in_map
            jp nc, md_off
            call cell_bc
            pop af
            add a, 56
            ld (hl), a
            inc hl
            ld (hl), 8
            jp md_on
md_off:     pop af
md_on:      pop bc
            pop de
            inc c
            dec e
            jp nz, md_y
            pop bc
            pop de
            inc b
            dec d
            jp nz, md_x
            ld b, 200
md_r:       push bc
            ld de, 799              ; Rand(40)
            ld bc, 40
            call rand_n
            ld hl, smx
            add a, (hl)
            sub 20
            push af
            ld de, 1057             ; Rand(30)
            ld bc, 30
            call rand_n
            ld hl, smy
            add a, (hl)
            sub 15
            ld c, a
            pop af
            ld b, a
            cp 118
            jp nc, md_n
            ld a, c
            cp 98
            jp nc, md_n
            call cell_bc
            ld e, (hl)
            inc hl
            ld d, (hl)
            dec hl
            bit 2, d
            jp nz, md_n
            bit 5, d
            jp nz, md_rad
            ld a, d
            or e
            jp nz, md_n
md_rad:     ld de, 52
            call put_hl
md_n:       pop bc
            djnz md_r
            ret

; ------------------------------------------------ sprites' starts
gen_train:  ld hl, 20
            ld de, (total_pop)
            or a
            sbc hl, de
            ret nc
            ld a, 4
            ld (train_dir), a
            call get_xy
            ld ix, sp_frame + 2 * 1
            ld de, 1
; sprite at IX: frame DE at tile (B, C)
sp_at:      ld (ix + 0), e
            ld (ix + 1), d
            ld d, b
            ld e, 16
            mul d, e
            ld (ix + 16), e
            ld (ix + 17), d
            ld d, c
            ld e, 16
            mul d, e
            ld (ix + 32), e
            ld (ix + 33), d
            ret
gen_copter: ld hl, (sp_frame + 2 * 2)
            ld a, h
            or l
            ret nz
            call get_xy
            ld ix, sp_frame + 2 * 2
            ld de, 5
            call sp_at
            ld hl, (sp_x + 2 * 2)
            ld (cop_hx), hl
            ld hl, (sp_y + 2 * 2)
            ld (cop_hy), hl
            ld de, 30
            add hl, de
            ld (sp_y + 2 * 2), hl
            ld de, 32               ; SRand(1000)
            ld bc, 1000
            call srand_n
            ld (traf_x), bc
            ld de, 40               ; SRand(800)
            ld bc, 800
            call srand_n
            ld (traf_y), bc
            ld hl, 1500
            ld (cop_life), hl
            ld hl, 0
            ld (cop_rep), hl
            ret
gen_plane:  ld hl, (sp_frame + 2 * 3)
            ld a, h
            or l
            ret nz
            call get_xy
            ld ix, sp_frame + 2 * 3
            ld a, b
            cp 101
            jp nc, gp_east
            ld de, 3
            call sp_at
            ld hl, (sp_x + 2 * 3)
            ld de, 200
            add hl, de
            jp gp_y
gp_east:    ld de, 7
            call sp_at
            ld hl, (sp_x + 2 * 3)
            ld de, 0 - 100
            add hl, de
            ld (sp_x + 2 * 3), hl
            ld de, 0 - 200
            add hl, de
gp_y:       ld (plane_x), hl
            ld hl, (sp_y + 2 * 3)
            ld de, 12
            add hl, de
            ld (sp_y + 2 * 3), hl
            ld (plane_y), hl
            ret
gen_ship:   call gs_chance
            jp nz, gs_2
            ld bc, $0400            ; the top: x 4 to 117
gs_1l:      call gs_water
            ld e, 5
            jp z, gs_make
            inc b
            ld a, b
            cp 118
            jp nz, gs_1l
gs_2:       call gs_chance
            jp nz, gs_3
            ld bc, $0001            ; the left: y 1 to 97
gs_2l:      call gs_water
            ld e, 3
            jp z, gs_make
            inc c
            ld a, c
            cp 98
            jp nz, gs_2l
gs_3:       call gs_chance
            jp nz, gs_4
            ld bc, $0463            ; the bottom
gs_3l:      call gs_water
            ld e, 1
            jp z, gs_make
            inc b
            ld a, b
            cp 118
            jp nz, gs_3l
gs_4:       call gs_chance
            ret nz
            ld bc, $7701            ; the right
gs_4l:      call gs_water
            ld e, 7
            jp z, gs_make
            inc c
            ld a, c
            cp 98
            jp nz, gs_4l
            ret
gs_chance:  ld de, D3
            jp rand_0
gs_water:   push bc                 ; Z if the cell is exactly CHANNEL
            call cell_bc
            pop bc
            ld a, (hl)
            cp 4
            ret nz
            inc hl
            ld a, (hl)
            or a
            ret
gs_make:    ld a, e
            ld (ship_dir), a
            ld d, 0
            ld ix, sp_frame + 2 * 4
            call sp_at
            ld hl, 0
            ld (ship_snd), hl
            ld a, 10
            ld (ship_new), a
            ld a, 1
            ld (ship_cnt), a
            ret

; ------------------------------------------------ traffic
; B, C = the place. Carry if the tile at HL is road or rail
road_hl:    inc hl
            ld a, (hl)
            dec hl
            and 3
            jp nz, ro_no
            ld a, (hl)
            cp 64
            jp c, ro_no
            cp 208
            ret c
            cp 224
            jp c, ro_no
            cp 239
            ret                     ; carry if 224-238
ro_no:      or a
            ret
; moves SMapX, SMapY to a road next to a 3x3 building: carry if there is one
find_road:  ld ix, fr_tab
            ld b, 12
fr_l:       push bc
            call get_xy
            ld a, b
            add a, (ix + 0)
            ld b, a
            ld a, c
            add a, (ix + 1)
            ld c, a
            call in_map
            jp nc, fr_n
            call cell_bc
            call road_hl
            jp c, fr_yes
fr_n:       inc ix
            inc ix
            pop bc
            djnz fr_l
            or a
            ret
fr_yes:     ld a, b
            ld (smx), a
            ld a, c
            ld (smy), a
            pop bc
            scf
            ret
fr_tab:     db 255, 254, 0, 254, 1, 254, 2, 255, 2, 0, 2, 1, 1, 2, 0, 2, 255, 2, 254, 1, 254, 0, 254, 255
; A = source (0 home, 1 shop, 2 factory): A = FFh no road, 0 no way, 1 got there
make_traf:  ld (mt_src), a
            call get_xy
            ld (mt_save), bc
            xor a
            ld (mt_n), a
            call find_road
            ld a, $FF
            ret nc
            ld a, (mt_src)          ; the range of tiles to reach
            add a, a
            add a, a
            ld e, a
            ld d, 0
            ld hl, mt_rng
            add hl, de
            ld e, (hl)
            inc hl
            ld d, (hl)
            inc hl
            ld (mt_lo), de
            ld e, (hl)
            inc hl
            ld d, (hl)
            ld (mt_hi), de
            call try_drive
            push af
            or a
            call nz, set_traf
            ld hl, (mt_save)
            ld a, h
            ld (smx), a
            ld a, l
            ld (smy), a
            pop af
            ret
mt_rng:     dw 423, 816, 249, 698, 249, 423
; from here B, C = the place and (mt_cell) its cell
try_drive:  call get_xy
            call cell_bc
            ld (mt_cell), hl
            ld a, 5
            ld (mt_ldir), a
            xor a
            ld (mt_z), a
td_l:       call try_go
            jp nc, td_stuck
            call drive_done
            jp c, td_yes
            jp td_inc
td_stuck:   ld a, (mt_n)
            or a
            ret z
            dec a
            ld (mt_n), a
            ld hl, mt_z
            inc (hl)
            inc (hl)
            inc (hl)
td_inc:     ld hl, mt_z
            inc (hl)
            ld a, (hl)
            cp 30
            jp c, td_l
            xor a
            ret
td_yes:     ld a, 1
            ret
; HL = the cell in direction A from (B, C), carry if on the map
from_map:   ld hl, (mt_cell)
            or a
            jp z, fm_up
            dec a
            jp z, fm_right
            dec a
            jp z, fm_down
            ld a, b
            or a
            ret z                   ; (carry clear)
            ld de, 0 - 200
            add hl, de
            scf
            ret
fm_up:      ld a, c
            or a
            ret z
            dec hl
            dec hl
            scf
            ret
fm_right:   ld a, b
            cp 119
            jp z, fm_no
            ld de, 200
            add hl, de
            scf
            ret
fm_down:    ld a, c
            cp 99
            jp z, fm_no
            inc hl
            inc hl
            scf
            ret
fm_no:      or a
            ret
try_go:     call rand3
            ld (mt_i), a
            ld a, 4
tg_l:       ld (mt_k), a
            ld a, (mt_i)
            and 3
            ld e, a
            ld a, (mt_ldir)
            cp e
            jp z, tg_n
            ld a, e
            call from_map
            jp nc, tg_n
            call road_hl
            jp c, tg_go
tg_n:       ld hl, mt_i
            inc (hl)
            ld a, (mt_k)
            dec a
            jp nz, tg_l
            or a
            ret
tg_go:      ld (mt_cell), hl
            ld a, (mt_i)
            and 3
            jp z, tg_u
            cp 2
            jp c, tg_r
            jp z, tg_d
            dec b
            jp tg_m
tg_u:       dec c
            jp tg_m
tg_r:       inc b
            jp tg_m
tg_d:       inc c
tg_m:       ld a, (mt_i)
            add a, 2
            and 3
            ld (mt_ldir), a
            ld a, (mt_z)
            rra
            jp nc, tg_yes
            ld a, (mt_n)
            cp 31
            jp nc, tg_yes
            inc a
            ld (mt_n), a
            ld e, a
            ld d, 0
            ld hl, mt_stack
            add hl, de
            add hl, de
            ld (hl), b
            inc hl
            ld (hl), c
tg_yes:     scf
            ret
drive_done: ld a, 4
dd_l:       ld (mt_k), a
            dec a
            call from_map
            jp nc, dd_zero
            call tile_hl
            jp dd_t
dd_zero:    ld de, 0
dd_t:       ld hl, (mt_lo)
            dec hl
            or a
            sbc hl, de
            jp nc, dd_n             ; tile < lo
            ld hl, (mt_hi)
            or a
            sbc hl, de
            jp nc, dd_yes
dd_n:       ld a, (mt_k)
            dec a
            jp nz, dd_l
            or a
            ret
dd_yes:     scf
            ret
set_traf:   ld a, (mt_n)
            or a
            ret z
            ld e, a
            ld d, 0
            dec a
            ld (mt_n), a
            ld hl, mt_stack
            add hl, de
            add hl, de
            ld b, (hl)
            inc hl
            ld c, (hl)
            call cell_bc
            call tile_hl
            or a
            jp nz, set_traf
            ld a, e
            cp 64
            jp c, set_traf
            cp 208
            jp nc, set_traf
            ld a, b
            srl a
            ld d, a
            ld e, 50
            mul d, e
            ld hl, TRAFFIC
            add hl, de
            ld a, c
            srl a
            ld e, a
            ld d, 0
            add hl, de
            ld a, (hl)
            add a, 50
            jp c, st_max
            cp 241
            jp c, st_put
st_max:     push hl
            ld d, b
            ld e, 16
            mul d, e
            ld (traf_x), de
            ld d, c
            ld e, 16
            mul d, e
            ld (traf_y), de
            pop hl
            ld a, 240
st_put:     ld (hl), a
            jp set_traf

; ------------------------------------------------ zones
do_zone:    ld hl, zone_cnt
            call inc_word
            call set_zpower
            ld (zpwr), a
            or a
            jp z, dz_1
            ld hl, pwrd_cnt
            call inc_word
dz_1:       ld de, (cchr9)
            ld hl, 693
            or a
            sbc hl, de
            jp c, do_special
            ld hl, 408
            or a
            sbc hl, de
            jp nc, do_res
            ld hl, 422
            or a
            sbc hl, de
            jp nc, do_hosp
            ld hl, 611
            or a
            sbc hl, de
            jp nc, do_com
            jp do_ind
; the power bit of this cell's word (CChr): A = powered
set_zpower: call test_cur
            ld c, a
            ld de, (cchr)
            res 7, d
            or a
            jp z, sz_put
            set 7, d
sz_put:     ld hl, (mp)
            call put_hl
            ld a, c
            ret
; A = CChr9's population
zone_pop:   ld de, (cchr9)
            ld hl, pop_table - 240
            add hl, de
            ld a, (hl)
            ret
add_word_a: ld e, a                 ; the word at HL + A
            ld d, 0
            jp add_hl_de
; A = the land's value less pollution as 0-3
cr_val:     ld hl, LANDV
            call half
            ld a, (hl)
            ld de, POLLUT
            add hl, de
            sub (hl)
            jp c, cv_0
            cp 30
            jp c, cv_0
            cp 80
            jp c, cv_1
            cp 150
            jp c, cv_2
            ld a, 3
            ret
cv_0:       xor a
            ret
cv_1:       ld a, 1
            ret
cv_2:       ld a, 2
            ret
; DE = the first of nine tiles to lay on the zone here
zone_plop:  ld (zp_base), de
            ld hl, (mp)
            ld de, 0 - 202
            add hl, de
            ld c, 3
zp_c1:      ld b, 3
zp_c2:      inc hl
            ld a, (hl)
            dec hl
            and 3
            jp nz, zp_c3
            ld a, (hl)
            cp 48
            jp c, zp_c3
            cp 64
            ret c
zp_c3:      inc hl
            inc hl
            djnz zp_c2
            ld de, 194
            add hl, de
            dec c
            jp nz, zp_c1
            ld hl, (mp)
            ld de, 0 - 202
            add hl, de
            ld de, (zp_base)
            ld a, d
            or $60                  ; BURNBIT, CONDBIT
            ld d, a
            call get_xy
            dec b
            dec c
            ld a, 3
zp_r:       ld (zp_i), a
            push bc
            push hl
            ld a, 3
zp_p:       ld (zp_j), a
            call test_pb
            or d
            ld (hl), e
            inc hl
            ld (hl), a
            dec hl
            inc de
            inc b
            push de
            ld de, 200
            add hl, de
            pop de
            ld a, (zp_j)
            dec a
            jp nz, zp_p
            pop hl
            inc hl
            inc hl
            pop bc
            inc c
            ld a, (zp_i)
            dec a
            jp nz, zp_r
            ld hl, (mp)
            ld e, (hl)
            inc hl
            ld d, (hl)
            ld (cchr), de
            call set_zpower
            ld hl, (mp)
            inc hl
            ld a, (hl)
            or $14                  ; ZONEBIT, BULLBIT
            ld (hl), a
            ret
; A = density, C = value: res (4 densities), com (5), ind (4)
plop_res:   ld hl, 261
            ld b, 4
            jp plop
plop_com:   ld hl, 432
            ld b, 5
            jp plop
plop_ind:   ld hl, 621
            ld b, 4
plop:       ld d, b
            ld e, c
            mul d, e
            add a, e
            ld d, a
            ld e, 9
            mul d, e
            add hl, de
            ex de, hl
            jp zone_plop
rog_8:      ld de, 32
            jp inc_rog
rog_m8:     ld de, 0 - 32
            jp inc_rog
; HL = z: carry if z > -350 and z - 26380 > Rand16()
grows:      push hl
            ld de, 0 - 349
            call less
            pop hl
            jp c, gr_no
            push hl
            call rand16
            pop de
gr_cmp:     ld bc, 0 - 26380        ; DE = z, HL = the random number
            ex de, hl
            add hl, bc
            ex de, hl
            jp less                 ; number < z - 26380
gr_no:      or a
            ret
; HL = z: carry if z < 350 and z + 26380 < Rand16()
shrinks:    push hl
            ld de, 350
            call less
            pop hl
            ret nc
            push hl
            call rand16
            pop de
            push hl
            ld hl, 26380
            add hl, de
            pop de
            jp less

do_res:     ld hl, res_z
            call inc_word
            ld hl, (cchr9)
            ld a, l
            cp 244
            jp nz, dr_big
            ld a, h
            or a
            jp nz, dr_big
            ld hl, (mp)             ; a free zone: its houses
            ld de, 0 - 202
            add hl, de
            ld bc, $0300
dr_f1:      push bc
            ld a, 3
dr_f2:      push af
            call is_house
            pop af
            inc hl
            inc hl
            dec a
            jp nz, dr_f2
            ld a, c
            pop bc
            ld c, a
            ld de, 194
            add hl, de
            djnz dr_f1
            ld a, c
            jp dr_pop
dr_big:     call zone_pop
dr_pop:     ld (zpop), a
            ld hl, res_pop
            call add_word_a
            ld de, D35
            ld bc, 35
            call rand_n
            ld c, a
            ld a, (zpop)
            ld b, a
            ld a, c
            cp b
            jp nc, dr_go            ; pop <= Rand(35): as if it got there
            xor a
            call make_traf
            inc a
            jp nz, dr_go
            call cr_val
            jp res_out
dr_go:      ld hl, (cchr9)
            ld a, h
            or a
            jp nz, dr_1in8
            ld a, l
            cp 244
            jp z, dr_now
dr_1in8:    call rand16
            ld a, l
            and 7
            ret nz
dr_now:     ld hl, LANDV
            call half
            ld a, (hl)
            ld de, POLLUT
            add hl, de
            sub (hl)
            jp nc, dr_v
            xor a
dr_v:       ld d, a
            ld e, 32
            mul d, e
            ld hl, 6000
            or a
            sbc hl, de
            jp nc, dr_v2
            ld de, 6000
dr_v2:      ld hl, (r_valve)
            add hl, de
            ld de, 0 - 3000
            add hl, de
            push hl
            call rand16
            ex de, hl               ; DE = r
            pop hl
            ld a, (zpwr)
            or a
            jp nz, dr_z
            ld hl, 0 - 500
dr_z:       ld (zz), hl
            push de
            ld de, 0 - 349
            call less
            pop de
            jp c, dr_shr
            push de
            ld hl, (zz)
            ex de, hl
            pop hl
            call gr_cmp
            jp nc, dr_shr
            ld a, (zpop)
            or a
            jp nz, dr_in
            ld de, D3
            call rand_0
            jp z, make_hosp
dr_in:      call cr_val
            jp res_in
dr_shr:     ld hl, (zz)
            call shrinks
            ret nc
            call cr_val
            jp res_out
make_hosp:  ld a, (need_hosp)
            dec a
            jp m, mh_2              ; 0 or -1
            xor a
            ld (need_hosp), a
            ld de, 405
            jp zone_plop
mh_2:       ld a, (need_church)
            dec a
            ret m
            xor a
            ld (need_church), a
            ld de, 414
            jp zone_plop
; A = value
res_in:     ld (zval), a
            ld hl, POLLUT
            call half
            ld a, (hl)
            cp 129
            ret nc
            ld hl, (cchr9)
            ld a, h
            or a
            jp nz, ri_big
            ld a, l
            cp 244
            jp nz, ri_big
            ld a, (zpop)
            cp 8
            jp nc, ri_full
            call build_house
            ld de, 4
            jp inc_rog
ri_full:    ld hl, POPDEN
            call half
            ld a, (hl)
            cp 65
            ret c
            ld a, (zval)
            ld c, a
            xor a
            call plop_res
            jp rog_8
ri_big:     ld a, (zpop)
            cp 40
            ret nc
            srl a
            srl a
            srl a
            dec a
            ld hl, zval
            ld c, (hl)
            call plop_res
            jp rog_8
res_out:    ld (zval), a
            ld a, (zpop)
            or a
            ret z
            cp 16
            jp z, ro_16
            jp c, ro_few
            sub 24
            srl a
            srl a
            srl a
            ld hl, zval
            ld c, (hl)
            call plop_res
            jp rog_m8
ro_16:      call rog_m8
            call get_xy
            call test_pb
            or $74
            ld d, a
            ld e, $F4
            ld hl, (mp)
            call put_hl
            dec b
            dec c
            ld de, 0 - 202
            add hl, de
            ld a, 3
r6_x:       ld (zp_i), a
            push bc
            ld a, 3
r6_y:       ld (zp_j), a
            call tile_hl
            or a
            jp nz, r6_do
            ld a, e
            cp 244
            jp z, r6_n
r6_do:      ld a, (zval)
            add a, $F9
            ld e, a
            call rand2_hl
            add a, e
            ld e, a
            ld a, $70
            adc a, 0                ; (F9h + 3 + 2 stays below 100h: no carry)
            ld d, a
            call test_pb
            or d
            ld d, a
            call put_hl
r6_n:       inc hl
            inc hl
            inc c
            ld a, (zp_j)
            dec a
            jp nz, r6_y
            ld de, 194
            add hl, de
            pop bc
            inc b
            ld a, (zp_i)
            dec a
            jp nz, r6_x
            ret
rand2_hl:   push hl
            call rand2
            pop hl
            ret
ro_few:     ld de, 0 - 4
            call inc_rog
            call get_xy
            dec b
            dec c
            ld hl, (mp)
            ld de, 0 - 202
            add hl, de
            ld ix, ro_brdr
            ld a, 3
rf_x:       ld (zp_i), a
            push bc
            ld a, 3
rf_y:       ld (zp_j), a
            push bc
            ld c, 0
            call is_house
            ld a, c
            pop bc
            or a
            jp nz, rf_got
            inc ix
            inc hl
            inc hl
            inc c
            ld a, (zp_j)
            dec a
            jp nz, rf_y
            ld de, 194
            add hl, de
            pop bc
            inc b
            ld a, (zp_i)
            dec a
            jp nz, rf_x
            ret
rf_got:     call test_pb
            or $70
            ld d, a
            ld a, (ix + 0)
            add a, $F0
            ld e, a
            pop bc
            jp put_hl
ro_brdr:    db 0, 3, 6, 1, 4, 7, 2, 5, 8

build_house:
            xor a
            ld (bh_best), a
            ld (bh_loc), a
            ld ix, bh_tab
            ld a, 1
bh_l:       ld (bh_z), a
            call get_xy
            ld a, b
            add a, (ix + 0)
            ld b, a
            ld a, c
            add a, (ix + 1)
            ld c, a
            call eval_lot
            or a
            jp z, bh_n
            ld c, a
            ld a, (bh_best)
            cp c
            jp z, bh_same
            jp nc, bh_n
            ld a, c
            ld (bh_best), a
            ld a, (bh_z)
            ld (bh_loc), a
bh_same:    ld de, D7
            call rand_0
            jp nz, bh_n
            ld a, (bh_z)
            ld (bh_loc), a
bh_n:       inc ix
            inc ix
            ld a, (bh_z)
            inc a
            cp 9
            jp nz, bh_l
            ld a, (bh_loc)
            or a
            ret z
            add a, a
            ld e, a
            ld d, 0
            ld ix, bh_tab - 2
            add ix, de
            call get_xy
            ld a, b
            add a, (ix + 0)
            ld b, a
            ld a, c
            add a, (ix + 1)
            ld c, a
            call cell_bc
            push hl
            call rand2
            ld e, a
            ld a, (zval)
            ld d, a
            add a, a
            add a, d
            add a, e
            add a, $F9
            ld e, a
            ld a, $70
            adc a, 0
            ld d, a
            call test_pb
            or d
            ld d, a
            pop hl
            jp put_hl
bh_tab:     db 255, 255, 0, 255, 1, 255, 255, 0, 1, 0, 255, 1, 0, 1, 1, 1
; A = the lot's score at (B, C); 0 stands for the C's -1 (both are passed over)
eval_lot:   call in_map
            jp nc, el_no
            call cell_bc
            call tile_hl
            or a
            jp nz, el_no
            ld a, e
            or a
            jp z, el_ok
            cp 240
            jp c, el_no
            cp 249
            jp nc, el_no
el_ok:      ld a, 1
            ld (el_s), a
            ld a, c
            or a
            jp z, el_1
            push hl
            dec hl
            dec hl
            call el_one
            pop hl
el_1:       ld a, b
            cp 119
            jp z, el_2
            push hl
            ld de, 200
            add hl, de
            call el_one
            pop hl
el_2:       ld a, c
            cp 99
            jp z, el_3
            push hl
            inc hl
            inc hl
            call el_one
            pop hl
el_3:       ld a, b
            or a
            jp z, el_4
            ld de, 0 - 200
            add hl, de
            call el_one
el_4:       ld a, (el_s)
            ret
el_no:      xor a
            ret
el_one:     ld e, (hl)
            inc hl
            ld a, (hl)
            ld d, a
            or e
            ret z
            ld a, d
            and 3
            ret nz
            ld a, e
            cp 207
            ret nc
            ld hl, el_s
            inc (hl)
            ret

do_com:     ld hl, com_z
            call inc_word
            call zone_pop
            ld (zpop), a
            ld hl, com_pop
            call add_word_a
            ld a, 1
            call traf_5
            inc a
            jp nz, dm_go
            call cr_val
            jp com_out
dm_go:      dec a
            ld (ztraf), a
            call rand16
            ld a, l
            and 7
            ret nz
            ld hl, com_rate
            call eighth
            ld e, (hl)
            inc hl
            ld d, (hl)
            ld hl, (c_valve)
            add hl, de
            call z_power
            ld a, (ztraf)
            or a
            jp z, dm_shr
            call grows
            jp nc, dm_shr
            call cr_val
            ld (zval), a
            ld hl, LANDV
            call half
            ld a, (hl)
            rlca
            rlca
            rlca
            and 7
            ld c, a
            ld a, (zpop)
            ld b, a
            ld a, c
            cp b
            ret c                   ; pop > land / 32
            ld a, b
            cp 5
            ret nc
            ld hl, zval
            ld c, (hl)
            call plop_com
            jp rog_8
dm_shr:     ld hl, (zz)
            call shrinks
            ret nc
            call cr_val
com_out:    ld c, a
            ld a, (zpop)
            or a
            ret z
            dec a
            jp z, co_1
            dec a
            call plop_com
            jp rog_m8
co_1:       ld de, 423
            call zone_plop
            jp rog_m8
; A = source: A = traffic, 1 if pop <= Rand(5)
traf_5:     push af
            ld de, D5
            ld bc, 5
            call rand_n
            ld c, a
            ld a, (zpop)
            ld b, a
            ld a, c
            cp b
            jp nc, t5_no
            pop af
            jp make_traf
t5_no:      pop af
            ld a, 1
            ret
; (zz) and HL = HL, or -500 without power
z_power:    ld a, (zpwr)
            or a
            jp nz, zw_1
            ld hl, 0 - 500
zw_1:       ld (zz), hl
            ret

do_ind:     ld hl, ind_z
            call inc_word
            call set_smoke
            call zone_pop
            ld (zpop), a
            ld hl, ind_pop
            call add_word_a
            ld a, 2
            call traf_5
            inc a
            jp nz, dn_go
            call rand1
            jp ind_out
dn_go:      call rand16
            ld a, l
            and 7
            ret nz
            ld hl, (i_valve)
            call z_power
            call grows
            jp nc, dn_shr
            call rand1
            ld c, a
            ld a, (zpop)
            cp 4
            ret nc
            call plop_ind
            jp rog_8
dn_shr:     ld hl, (zz)
            call shrinks
            ret nc
            call rand1
ind_out:    ld c, a
            ld a, (zpop)
            or a
            ret z
            dec a
            jp z, in_1
            dec a
            call plop_ind
            jp rog_m8
in_1:       ld de, 612
            call zone_plop
            jp rog_m8
rand1:      ld de, D1
            ld bc, 1
            jp rand_n

set_smoke:  ld hl, (cchr9)
            ld de, 0 - 625
            add hl, de
            ret nc
            srl h
            rr l
            srl h
            rr l
            srl h
            rr l
            ld a, l
            and 7
            ld d, a
            ld e, 12
            mul d, e
            ld ix, smoke_table
            add ix, de
            ld a, (ix + 0)
            or (ix + 1)
            or (ix + 4)
            ret z                   ; no smoke on this one
            ld hl, (mp)             ; the first smoking tile
            ld e, (ix + 0)
            ld d, (ix + 1)
            add hl, de
            call tile_hl
            ld a, (zpwr)
            or a
            jp z, sk_off
            ld a, e
            cp (ix + 4)
            ret nz
            ld a, d
            cp (ix + 5)
            ret nz
            ld e, (ix + 6)
            ld d, (ix + 7)
            call put_hl
            ld hl, (mp)
            ld e, (ix + 2)
            ld d, (ix + 3)
            add hl, de
            ld e, (ix + 8)
            ld d, (ix + 9)
            jp put_hl
sk_off:     push hl
            ld l, (ix + 4)
            ld h, (ix + 5)
            or a
            sbc hl, de
            pop hl
            ret nc                  ; not beyond st1
            ld a, (ix + 4)
            ld (hl), a
            inc hl
            ld a, (ix + 5)
            or $60
            ld (hl), a
            ld hl, (mp)
            ld e, (ix + 2)
            ld d, (ix + 3)
            add hl, de
            ld a, (ix + 10)
            ld (hl), a
            inc hl
            ld a, (ix + 11)
            or $60
            ld (hl), a
            ret

do_hosp:    ld a, e
            cp 409 - 256
            jp z, dh_h
            cp 418 - 256
            ret nz
            ld hl, church_pop
            call inc_word
            ld a, (city_time)
            and 15
            ld de, 418
            ld b, 3
            call z, repair
            ld a, (need_church)
            jp dh_end
dh_h:       ld hl, hosp_pop
            call inc_word
            ld a, (city_time)
            and 15
            ld de, 409
            ld b, 3
            call z, repair
            ld a, (need_hosp)
dh_end:     inc a
            ret nz
            ld de, D20
            call rand_0
            ret nz
            ld de, 240
            jp zone_plop
; DE = the centre's tile, B = the side: fills holes (tile 0)
repair:     ld a, e
            sub b
            ld e, a
            jp nc, rp_1
            dec d
rp_1:       dec de                  ; centre - side - 1
            ld hl, (mp)
            push de
            ld de, 0 - 202
            add hl, de
            pop de
            ld c, b
rp_y:       push bc
            push hl
            ld b, c
rp_x:       inc hl
            ld a, (hl)
            dec hl
            and 3
            or (hl)
            jp nz, rp_n
            ld (hl), e
            inc hl
            ld a, d
            or $60
            ld (hl), a
            dec hl
rp_n:       inc de
            push de
            ld de, 200
            add hl, de
            pop de
            djnz rp_x
            pop hl
            inc hl
            inc hl
            pop bc
            djnz rp_y
            ret

; ------------------------------------------------ special buildings
do_special: ld a, d
            cp 2
            jp z, sp_2
            cp 3
            ret nz
            ld a, e
            cp 774 - 768
            jp z, sp_police
            cp 784 - 768
            jp z, sp_stad
            cp 800 - 768
            jp z, sp_full
            cp 816 - 768
            jp z, sp_nuke
            ret
sp_2:       ld a, e
            cp 698 - 512
            jp z, sp_port
            cp 716 - 512
            jp z, sp_air
            cp 750 - 512
            jp z, sp_coal
            cp 765 - 512
            jp z, sp_fire
            ret
; repairs a building of tile DE, side B, when the time has no bits of A
maybe:      ld c, a
            ld a, (city_time)
            and c
            ret nz
            jp repair
push_stack: ld hl, (ps_n)
            ld de, 2998
            or a
            sbc hl, de
            ret nc
            ld hl, (ps_n)
            inc hl
            ld (ps_n), hl
            add hl, hl
            ld de, PSTACK
            add hl, de
            ld a, (smx)
            ld (hl), a
            inc hl
            ld a, (smy)
            ld (hl), a
            ret
; DE -> the cell HL bytes from this one
put_off:    push de
            ld de, (mp)
            add hl, de
            pop de
            jp put_hl
sp_coal:    ld hl, coal_pop
            call inc_word
            ld de, 750
            ld b, 4
            ld a, 15
            call maybe
            call push_stack
            ld hl, 200 - 2
            ld de, 916 + $C800
            call put_off
            ld hl, 400 - 2
            ld de, 920 + $C800
            call put_off
            ld hl, 200
            ld de, 924 + $C800
            call put_off
            ld hl, 400
            ld de, 928 + $C800
            jp put_off
sp_nuke:    ld a, (game_level)
            ld e, a
            ld d, 0
            ld hl, nk_tab
            add hl, de
            ld e, (hl)
            call rand_0
            jp nz, nk_ok
            ld a, (disasters_on)
            or a
            jp nz, meltdown
nk_ok:      ld hl, nuke_pop
            call inc_word
            ld de, 816
            ld b, 4
            ld a, 7
            call maybe
            call push_stack
            ld hl, 2
            ld de, $CBB8
            jp put_off
nk_tab:     db 1, 2, 3              ; 32767 / 30001, 15001, 9001
sp_fire:    ld hl, firest_pop
            call inc_word
            ld de, 765
            ld b, 3
            ld a, 7
            call maybe
            ld hl, (fire_effect)
            ld de, fire_st
            jp station
sp_police:  ld hl, police_pop
            call inc_word
            ld de, 774
            ld b, 3
            ld a, 7
            call maybe
            ld hl, (police_effect)
            ld de, police
station:    push de
            ld a, (zpwr)
            or a
            jp nz, sn_on
            sra h
            rr l
sn_on:      push hl
            call find_road
            pop hl
            jp c, sn_road
            sra h
            rr l
sn_road:    ex de, hl               ; DE = the effect
            pop hl
            push de
            call eighth
            pop de
            jp add_hl_de
sp_stad:    ld hl, stad_pop
            call inc_word
            ld de, 784
            ld b, 4
            ld a, 15
            call maybe
            ld a, (zpwr)
            or a
            ret z
            ld a, (city_time)
            and 31
            ret nz
            ld de, 800
            call draw_stad
            ld hl, 200
            ld de, $8BA4
            call put_off
            ld hl, 202
            ld de, $8BAC
            jp put_off
sp_full:    ld hl, stad_pop
            call inc_word
            ld a, (city_time)
            and 7
            ret nz
            ld de, 784
draw_stad:  ld hl, 0 - 5
            add hl, de
            ld a, h
            or $E0
            ld d, a
            ld e, l
            ld hl, (mp)
            ld bc, 0 - 202
            add hl, bc
            ld a, 4
ds_y:       push hl
            ld b, 4
ds_x:       ld (hl), e
            inc hl
            ld (hl), d
            dec hl
            inc de
            push de
            ld de, 200
            add hl, de
            pop de
            djnz ds_x
            pop hl
            inc hl
            inc hl
            dec a
            jp nz, ds_y
            ld hl, (mp)
            inc hl
            ld a, (hl)
            or $84                  ; ZONEBIT, PWRBIT
            ld (hl), a
            ret
sp_air:     ld hl, aport_pop
            call inc_word
            ld de, 716
            ld b, 6
            ld a, 7
            call maybe
            ld hl, (mp)
            ld de, 198
            add hl, de
            ld a, (zpwr)
            or a
            jp nz, ai_on
            ld de, $62C7
            jp put_hl
ai_on:      call tile_hl
            ld a, d
            cp 711 / 256
            jp nz, ai_2
            ld a, e
            cp 711 - 512
            jp nz, ai_2
            ld de, $EB40
            call put_hl
ai_2:       ld de, D5
            call rand_0
            jp z, gen_plane
            ld de, D12
            call rand_0
            jp z, gen_copter
            ret
sp_port:    ld hl, port_pop
            call inc_word
            ld de, 698
            ld b, 4
            ld a, 7
            call maybe
            ld hl, (sp_frame + 2 * 4)
            ld a, h
            or l
            ret nz
            ld a, (zpwr)
            or a
            ret z
            jp gen_ship

; ------------------------------------------------ what MapScan reads and changes
smx:        db 0
smy:        db 0
cchr:       dw 0
cchr9:      dw 0
mp:         dw 0
scan_x:     db 0
scan_y:     db 0
zpwr:       db 0
zpop:       db 0
zval:       db 0
ztraf:      db 0
zz:         dw 0
zp_base:    dw 0
zp_i:       db 0
zp_j:       db 0
bh_best:    db 0
bh_loc:     db 0
bh_z:       db 0
el_s:       db 0
mt_src:     db 0
mt_save:    dw 0
mt_n:       db 0
mt_lo:      dw 0
mt_hi:      dw 0
mt_cell:    dw 0
mt_ldir:    db 0
mt_z:       db 0
mt_i:       db 0
mt_k:       db 0
mt_stack:   defs 66
; the C's variables, as test/mapcheck.py loads and compares them
ms_vars:
fire_cnt:   dw 0
road_total: dw 0
rail_total: dw 0
com_pop:    dw 0
ind_pop:    dw 0
res_z:      dw 0
com_z:      dw 0
ind_z:      dw 0
hosp_pop:   dw 0
church_pop: dw 0
police_pop: dw 0
firest_pop: dw 0
stad_pop:   dw 0
coal_pop:   dw 0
nuke_pop:   dw 0
port_pop:   dw 0
aport_pop:  dw 0
zone_cnt:   dw 0
pwrd_cnt:   dw 0
r_valve:    dw 0
c_valve:    dw 0
i_valve:    dw 0
road_effect: dw 0
fire_effect: dw 0
police_effect: dw 0
total_pop:  dw 0
flood_cnt:  dw 0
msg_port:   dw 0
traf_x:     dw 0
traf_y:     dw 0
cop_life:   dw 0
cop_rep:    dw 0
cop_hx:     dw 0
cop_hy:     dw 0
plane_x:    dw 0
plane_y:    dw 0
ship_snd:   dw 0
sp_frame:   defs 16
sp_x:       defs 16
sp_y:       defs 16
city_time:  db 0
game_level: db 0
disasters_on: db 0
need_hosp:  db 0
need_church: db 0
crash_x:    db 0
crash_y:    db 0
train_dir:  db 0
ship_dir:   db 0
ship_new:   db 0
ship_cnt:   db 0
ms_vars_end:
rate_og:    defs 390
rn_ptr:     dw 0
rn_sum:     dw 0
rn_ring:    defs 12
rn_end:
sn_ptr:     dw 0
sn_sum:     dw 0
sn_ring:    defs 12
sn_end:
