; The simulation's scans (Remake_SDL3/src/scan.c, zone.c, traffic.c), checked against the C by test/simcheck.py.
; Slots while they run: 0-1 the overlays (pages 70-71), 2-4 the map, 7 scratch (72) or power (73).
; The power scan uses slots 0-1 and 4 its own way.
SIM_PAGE    EQU 70
LANDV       EQU $0000           ; 60x50 bytes each, column by column
POLLUT      EQU 3000
POPDEN      EQU 6000
CRIME       EQU 9000
TRAFFIC     EQU 12000
TERRAIN     EQU 15000           ; 30x25
TEM         EQU $E000           ; 62x52 with a border of zeros, as are TEM2 (and QTEM, 32x27)
TEM2        EQU $E000 + 3224
QTEM        EQU $E000 + 6448
POWERMAP    EQU $E000           ; page 73: 1 bit a tile, y*16 + x/8
PSTACK      EQU $E000 + 1600    ; x, y pairs, from 1
STRIDE      EQU 52
QSTRIDE     EQU 27

sim_slots:  nextreg $50, SIM_PAGE
            nextreg $51, SIM_PAGE + 1
            nextreg $57, SIM_PAGE + 2
            ret

; ------------------------------------------------ DecTrafficMem
dec_traffic:
            call sim_slots
            ld hl, TRAFFIC
            ld de, 3000
dt_next:    ld a, (hl)
            cp 25
            jp c, dt_zero
            cp 201
            jp c, dt_24
            sub 10
dt_24:      sub 24
            jp dt_put
dt_zero:    xor a
dt_put:     ld (hl), a
            inc hl
            dec de
            ld a, d
            or e
            jp nz, dt_next
            ret

; ------------------------------------------------ smoothing
; HL = padded source's first cell, IY = padded destination's first cell (both TEM or TEM2)
smooth:     ld b, 60
sm_col:     push bc
            push hl
            ld de, 0 - STRIDE
            add hl, de
            ex de, hl               ; DE = the column before
            pop hl
            push hl
            ld bc, STRIDE
            add hl, bc
            ld b, h
            ld c, l                 ; BC = the column after
            pop hl
            ld a, 50
sm_cell:    ld (sm_n), a
            ld ixh, 0
            ld a, (bc)
            inc bc
            add a, (hl)
            jp nc, sm_1
            inc ixh
sm_1:       dec hl
            add a, (hl)
            jp nc, sm_2
            inc ixh
sm_2:       inc hl
            inc hl
            add a, (hl)
            jp nc, sm_3
            inc ixh
sm_3:       ex de, hl
            add a, (hl)
            inc hl
            ex de, hl
            jp nc, sm_4
            inc ixh
sm_4:       srl a
            srl a
            ld (iy + 0), a
            ld a, ixh
            rrca
            rrca
            and $C0
            or (iy + 0)
            ld (iy + 0), a
            inc iy
            ld a, (sm_n)
            dec a
            jp nz, sm_cell
            inc hl                  ; past the border
            inc hl
            inc iy
            inc iy
            pop bc
            djnz sm_col
            ret
sm_n:       db 0

smooth12:   ld hl, TEM + STRIDE + 1
            ld iy, TEM2 + STRIDE + 1
            jp smooth
smooth21:   ld hl, TEM2 + STRIDE + 1
            ld iy, TEM + STRIDE + 1
            jp smooth

clear_tem:  ld hl, TEM              ; all the scratch, borders too
            ld de, TEM + 1
            ld bc, 3224 + 3224 + 864 - 1
            ld (hl), 0
            ldir
            ret

; HL = a 15x13 word map, smoothed in place (smooth_st)
smooth_st:  push hl
            ld hl, st_pad
            ld de, st_pad + 1
            ld bc, 17 * 30 - 1
            ld (hl), 0
            ldir
            pop hl
            push hl
            ld de, st_pad + 32
            ld a, 15
ss_copy:    ld bc, 26
            ldir
            inc de
            inc de
            inc de
            inc de
            dec a
            jp nz, ss_copy
            pop hl
            ld ix, st_pad + 32
            ld b, 15
ss_col:     push bc
            ld b, 13
ss_cell:    push bc
            push hl
            ld l, (ix - 2)
            ld h, (ix - 1)
            ld e, (ix + 2)
            ld d, (ix + 3)
            add hl, de
            ld e, (ix - 30)
            ld d, (ix - 29)
            add hl, de
            ld e, (ix + 30)
            ld d, (ix + 31)
            add hl, de
            sra h
            rr l
            sra h
            rr l
            ld e, (ix + 0)
            ld d, (ix + 1)
            add hl, de
            sra h
            rr l
            ex de, hl
            pop hl
            ld (hl), e
            inc hl
            ld (hl), d
            inc hl
            inc ix
            inc ix
            pop bc
            djnz ss_cell
            ld de, 4
            add ix, de
            pop bc
            djnz ss_col
            ret

; ------------------------------------------------ FireAnalysis
fire_analysis:
            ld hl, fire_st
            call smooth_st
            ld hl, fire_st
            call smooth_st
            ld hl, fire_st
            call smooth_st
            ld hl, fire_st
            ld de, fire_rate
            ld bc, 390
            ldir
            ret

; ------------------------------------------------ PopDenScan
popden_scan:
            call sim_slots
            call clear_tem
            xor a
            ld (pd_n), a
            ld (pd_n + 1), a
            ld hl, 0
            ld (pd_xt), hl
            ld (pd_yt), hl
            ld (pd_xt + 2), a
            ld (pd_yt + 2), a
            ld (pd_x), a
            ld hl, MAPBASE + 1
pd_col:     xor a
            ld b, a
pd_cell:    bit 2, (hl)             ; ZONEBIT
            jp nz, pd_zone
pd_next:    inc hl
            inc hl
            inc b
            ld a, b
            cp 100
            jp nz, pd_cell
            ld a, (pd_x)
            inc a
            ld (pd_x), a
            cp 120
            jp nz, pd_col
            jp pd_done
pd_zone:    push bc
            push hl
            ld a, (hl)
            and 3
            ld d, a
            dec hl
            ld e, (hl)              ; DE = tile
            push hl
            or a
            jp nz, pd_table
            ld a, e
            cp 244
            jp z, pd_free
pd_table:   ld hl, zpop_table
            add hl, de
            ld a, (hl)
pd_have:    pop hl
            ld (pd_z), a
            ld a, (pd_x)            ; tem[x/2][y/2] = z
            srl a
            ld d, a
            ld e, STRIDE
            mul d, e
            ld hl, TEM + STRIDE + 1
            add hl, de
            ld a, b
            srl a
            ld e, a
            ld d, 0
            add hl, de
            ld a, (pd_z)
            ld (hl), a
            ld e, b                 ; the sums
            ld d, 0
            ld hl, (pd_yt)
            add hl, de
            ld (pd_yt), hl
            jp nc, pd_y1
            ld hl, pd_yt + 2
            inc (hl)
pd_y1:      ld a, (pd_x)
            ld e, a
            ld d, 0
            ld hl, (pd_xt)
            add hl, de
            ld (pd_xt), hl
            jp nc, pd_x1
            ld hl, pd_xt + 2
            inc (hl)
pd_x1:      ld hl, (pd_n)
            inc hl
            ld (pd_n), hl
            pop hl
            pop bc
            jp pd_next
; a free zone: the houses (249-260) among the 9 cells, 8 each, at most 254 / 8 = always fits (72)
pd_free:    pop hl
            push hl
            ld c, 0
            ld de, 0 - 202
            add hl, de
            ld a, 3
pf_col:     ld (pf_n), a
            ld a, 3
pf_cell:    push af
            call is_house
            pop af
            inc hl
            inc hl
            dec a
            jp nz, pf_cell
            ld de, 194
            add hl, de
            ld a, (pf_n)
            dec a
            jp nz, pf_col
            ld a, c
            add a, a
            add a, a
            add a, a
            jp pd_have
is_house:   inc hl
            ld a, (hl)
            dec hl
            and 3
            cp 1
            jp z, ih_hi
            or a
            ret nz
            ld a, (hl)
            cp 249
            ret c
            inc c
            ret
ih_hi:      ld a, (hl)              ; 256-260
            cp 5
            ret nc
            inc c
            ret
pd_done:    call smooth12
            call smooth21
            call smooth12
            ld hl, TEM2 + STRIDE + 1
            ld de, POPDEN
            ld c, 60
pd_out:     ld b, 50
pd_out1:    ld a, (hl)
            add a, a
            ld (de), a
            inc hl
            inc de
            djnz pd_out1
            inc hl
            inc hl
            dec c
            jp nz, pd_out
; DistIntMarket, with the centre from the last time
            ld hl, (res_pop)
            ld de, 300
            ld b, 0
di_div:     or a
            sbc hl, de
            jp c, di_m
            inc b
            ld a, b
            cp 30
            jp c, di_div
di_m:       ld a, b
            ld (pd_z), a            ; m
            ld hl, com_rate
            ld b, 0                 ; x
di_col:     push hl
            ld a, (cc_x)
            sub b
            jp nc, di_abs
            neg
di_abs:     ld c, a                 ; |CCx - x|, 0-119
            ld a, 15
            sub c
            ld c, a                 ; signed
            jp m, di_neg
            ld d, a
            ld a, (pd_z)
            ld e, a
            mul d, e
            ld hl, 500
            or a
            sbc hl, de
            jp nc, di_put
            ld de, 500
            jp di_put
di_neg:     neg
            ld d, a
            ld a, (pd_z)
            ld e, a
            mul d, e
            ld hl, 0
            or a
            sbc hl, de
            ex de, hl
di_put:     pop hl
            ld c, 13
di_row:     ld (hl), e
            inc hl
            ld (hl), d
            inc hl
            dec c
            jp nz, di_row
            inc b
            ld a, b
            cp 15
            jp nz, di_col
; the new centre
            ld de, (pd_n)
            ld a, d
            or e
            jp nz, pd_avg
            ld a, 60
            ld (cc_x), a
            ld a, 50
            ld (cc_y), a
            jp pd_c2
pd_avg:     ld hl, (pd_xt)
            ld a, (pd_xt + 2)
            call div24
            ld (cc_x), a
            ld de, (pd_n)
            ld hl, (pd_yt)
            ld a, (pd_yt + 2)
            call div24
            ld (cc_y), a
pd_c2:      ld a, (cc_x)
            srl a
            ld (cc_x2), a
            ld a, (cc_y)
            srl a
            ld (cc_y2), a
            ret
pd_x:       db 0
pd_z:       db 0
pf_n:       db 0
pd_n:       dw 0
pd_xt:      db 0, 0, 0
pd_yt:      db 0, 0, 0

; A:HL / DE, quotient below 256 in A: 8 steps of shift and subtract of DE*256
div24:      ld c, a                 ; C:HL; remainder in C:H:L, compare the top 16 bits (C:H) with DE each step
            ld b, 8
            ld ixl, 0
dv_bit:     add hl, hl              ; C:H:L <<= 1, carry kept in IXH
            ld ixh, 0
            ld a, c
            rla
            ld c, a
            jp nc, dv_nc
            inc ixh
dv_nc:      ld a, h
            sub e
            ld (dv_t), a
            ld a, c
            sbc a, d
            jp nc, dv_take
            ld a, ixh
            or a
            jp z, dv_no
            ld a, h
            sub e
            ld (dv_t), a
            ld a, c
            sbc a, d
dv_take:    ld c, a
            ld a, (dv_t)
            ld h, a
            ld a, ixl
            add a, a
            inc a
            ld ixl, a
            djnz dv_bit
            ld a, ixl
            ret
dv_no:      ld a, ixl
            add a, a
            ld ixl, a
            djnz dv_bit
            ld a, ixl
            ret
dv_t:       db 0

; ------------------------------------------------ PTLScan
ptl_scan:   call sim_slots
            call clear_tem
            ld hl, 0
            ld (lv_n), hl
            ld (lv_t), hl
            xor a
            ld (lv_t + 2), a
            ld (pt_x), a
            ld hl, MAPBASE
            ld (pt_map), hl
            ld hl, TEM + STRIDE + 1
            ld (pt_tem), hl
            ld hl, LANDV
            ld (pt_i), hl
pt_col:     xor a
            ld (pt_y), a
pt_cell:    ld hl, 0
            ld (pt_pl), hl
            xor a
            ld (pt_dev), a
            ld hl, (pt_map)
            call pt_one
            ld hl, (pt_map)
            inc hl
            inc hl
            call pt_one
            ld hl, (pt_map)
            ld de, 200
            add hl, de
            call pt_one
            ld hl, (pt_map)
            ld de, 202
            add hl, de
            call pt_one
            ld hl, (pt_map)
            ld de, 4
            add hl, de
            ld (pt_map), hl
            ld hl, (pt_pl)          ; tem = pl, 250 if below 0
            bit 7, h
            jp z, pt_pos
            ld l, 250
pt_pos:     ld a, l
            ld hl, (pt_tem)
            ld (hl), a
            inc hl
            ld (pt_tem), hl
            ld a, (pt_dev)
            or a
            jp nz, pt_dev1
            ld hl, (pt_i)
            ld (hl), 0
            jp pt_next
pt_dev1:    ld a, (cc_x2)           ; distance from the centre, at most 32
            ld b, a
            ld a, (pt_x)
            sub b
            jp nc, pt_ax
            neg
pt_ax:      ld c, a
            ld a, (cc_y2)
            ld b, a
            ld a, (pt_y)
            sub b
            jp nc, pt_ay
            neg
pt_ay:      add a, c
            cp 33
            jp c, pt_d32
            ld a, 32
pt_d32:     ld b, a
            ld a, 34
            sub b
            add a, a
            add a, a                ; 8-136
            ld l, a
            ld h, 0
            push hl                 ; + terrain
            ld a, (pt_x)
            srl a
            ld d, a
            ld e, 25
            mul d, e
            ld hl, TERRAIN
            add hl, de
            ld a, (pt_y)
            srl a
            ld e, a
            ld d, 0
            add hl, de
            ld e, (hl)
            pop hl
            add hl, de
            push hl                 ; - pollution
            ld hl, (pt_i)
            ld de, POLLUT
            add hl, de
            ld e, (hl)
            ld d, 0
            ld bc, CRIME - POLLUT
            add hl, bc
            ld a, (hl)
            pop hl
            or a
            sbc hl, de
            cp 191
            jp c, pt_nocr
            ld de, 20
            or a
            sbc hl, de
pt_nocr:    bit 7, h                ; 1 to 250
            jp nz, pt_min
            ld a, h
            or a
            jp nz, pt_max
            ld a, l
            or a
            jp z, pt_min
            cp 251
            jp c, pt_lv
pt_max:     ld a, 250
            jp pt_lv
pt_min:     ld a, 1
pt_lv:      ld hl, (pt_i)
            ld (hl), a
            ld e, a
            ld d, 0
            ld hl, (lv_t)
            add hl, de
            ld (lv_t), hl
            jp nc, pt_lt
            ld hl, lv_t + 2
            inc (hl)
pt_lt:      ld hl, (lv_n)
            inc hl
            ld (lv_n), hl
pt_next:    ld hl, (pt_i)
            inc hl
            ld (pt_i), hl
            ld a, (pt_y)
            inc a
            ld (pt_y), a
            cp 50
            jp nz, pt_cell
            ld hl, (pt_tem)
            inc hl
            inc hl
            ld (pt_tem), hl
            ld hl, (pt_map)         ; the second column of the pair is done too
            ld de, 200
            add hl, de
            ld (pt_map), hl
            ld a, (pt_x)
            inc a
            ld (pt_x), a
            cp 60
            jp nz, pt_col
            ld hl, (lv_t)
            ld a, (lv_t + 2)
            ld de, (lv_n)
            call avg24
            ld (lv_avg), a
            call smooth12
            call smooth21
; pollution: the sum, the count, the worst place
            ld hl, 0
            ld (lv_n), hl
            ld (lv_t), hl
            xor a
            ld (lv_t + 2), a
            ld (pl_max), a
            ld (pt_x), a
            ld hl, TEM + STRIDE + 1
            ld de, POLLUT
pl_col:     ld b, 0
pl_cell:    ld a, (hl)
            ld (de), a
            inc hl
            inc de
            or a
            jp z, pl_next
            push hl
            push de
            ld c, a
            ld e, a
            ld d, 0
            ld hl, (lv_t)
            add hl, de
            ld (lv_t), hl
            jp nc, pl_1
            ld hl, lv_t + 2
            inc (hl)
pl_1:       ld hl, (lv_n)
            inc hl
            ld (lv_n), hl
            ld a, (pl_max)
            cp c
            jp nc, pl_2
            ld a, c
            ld (pl_max), a
            ld a, (pt_x)
            add a, a
            ld (pol_x), a
            ld a, b
            add a, a
            ld (pol_y), a
pl_2:       pop de
            pop hl
pl_next:    inc b
            ld a, b
            cp 50
            jp nz, pl_cell
            inc hl
            inc hl
            ld a, (pt_x)
            inc a
            ld (pt_x), a
            cp 60
            jp nz, pl_col
            ld hl, (lv_t)
            ld a, (lv_t + 2)
            ld de, (lv_n)
            call avg24
            ld (pol_avg), a
; terrain
            ld ix, QTEM + QSTRIDE + 1
            ld hl, TERRAIN
            ld c, 30
tr_col:     ld b, 25
tr_cell:    push bc
            push hl
            ld l, (ix - 1)
            ld h, 0
            ld d, h
            ld e, (ix + 1)
            add hl, de
            ld e, (ix - QSTRIDE)
            add hl, de
            ld e, (ix + QSTRIDE)
            add hl, de
            srl h
            rr l
            srl h
            rr l
            ld e, (ix + 0)
            add hl, de
            srl h
            rr l
            ld a, l
            pop hl
            ld (hl), a
            inc hl
            inc ix
            pop bc
            djnz tr_cell
            inc ix
            inc ix
            dec c
            jp nz, tr_col
            ret
; one map cell at HL
pt_one:     ld e, (hl)
            inc hl
            ld a, (hl)
            and 3
            ld d, a
            jp nz, po_tile
            ld a, e
            or a
            ret z
            cp 44
            jp nc, po_tile
            ld a, (pt_x)            ; water or woods: Qtem + 15
            srl a
            ld d, a
            ld e, QSTRIDE
            mul d, e
            ld hl, QTEM + QSTRIDE + 1
            add hl, de
            ld a, (pt_y)
            srl a
            ld e, a
            ld d, 0
            add hl, de
            ld a, (hl)
            add a, 15
            ld (hl), a
            ret
po_tile:    ld a, d
            or a
            jp nz, po_dev
            ld a, e
            cp 64
            jp c, po_val
po_dev:     ld a, 1
            ld (pt_dev), a
po_val:     ld hl, pval_table
            add hl, de
            ld a, (hl)
            ld e, a
            rla
            sbc a, a
            ld d, a
            ld hl, (pt_pl)
            add hl, de
            ld (pt_pl), hl
            ret
avg24:      ld b, a
            ld a, d
            or e
            ret z
            ld a, b
            jp div24
pt_x:       db 0
pt_y:       db 0
pt_dev:     db 0
pt_pl:      dw 0
pt_map:     dw 0
pt_tem:     dw 0
pt_i:       dw 0
lv_n:       dw 0
lv_t:       db 0, 0, 0
pl_max:     db 0

; ------------------------------------------------ CrimeScan
crime_scan: call sim_slots
            ld hl, police
            call smooth_st
            ld hl, police
            call smooth_st
            ld hl, police
            call smooth_st
            ld hl, 0
            ld (lv_n), hl
            ld (lv_t), hl
            xor a
            ld (lv_t + 2), a
            ld (pt_x), a
            ld hl, LANDV
cr_col:     xor a
            ld (pt_y), a
cr_cell:    ld a, (hl)
            or a
            jp nz, cr_dev
            push hl
            ld de, CRIME
            add hl, de
            ld (hl), 0
            pop hl
            jp cr_next
cr_dev:     push hl
            ld c, a
            ld de, POPDEN
            add hl, de
            ld e, (hl)
            ld d, 0
            ld hl, 128
            add hl, de
            ld e, c
            or a
            sbc hl, de              ; 128 - land + density
            bit 7, h
            jp nz, cr_300
            push hl
            ld de, 301
            or a
            sbc hl, de
            pop hl
            jp c, cr_300
            ld hl, 300
cr_300:     push hl
            ld a, (pt_x)
            srl a
            srl a
            ld d, a
            ld e, 26
            mul d, e
            ld hl, police
            add hl, de
            ld a, (pt_y)
            srl a
            srl a
            add a, a
            ld e, a
            ld d, 0
            add hl, de
            ld e, (hl)
            inc hl
            ld d, (hl)
            pop hl
            or a
            sbc hl, de
            bit 7, h
            jp nz, cr_zero
            ld a, h
            or a
            jp nz, cr_250
            ld a, l
            cp 251
            jp c, cr_put
cr_250:     ld a, 250
            jp cr_put
cr_zero:    xor a
cr_put:     ld c, a
            pop hl
            push hl
            ld de, CRIME
            add hl, de
            ld (hl), a
            ld e, c
            ld d, 0
            ld hl, (lv_t)
            add hl, de
            ld (lv_t), hl
            jp nc, cr_1
            ld hl, lv_t + 2
            inc (hl)
cr_1:       ld hl, (lv_n)
            inc hl
            ld (lv_n), hl
            pop hl
cr_next:    inc hl
            ld a, (pt_y)
            inc a
            ld (pt_y), a
            cp 50
            jp nz, cr_cell
            ld a, (pt_x)
            inc a
            ld (pt_x), a
            cp 60
            jp nz, cr_col
            ld hl, (lv_t)
            ld a, (lv_t + 2)
            ld de, (lv_n)
            call avg24
            ld (crime_avg), a
            ld hl, police
            ld de, police_eff
            ld bc, 390
            ldir
            ret

; ------------------------------------------------ DoPowerScan   (ps_n, max_power set before)
; Same walk and same order as the C, on a work map of a byte a tile (slots 0-1, pages 74-75):
; address (x + 1) * 128 + y + 1; 1 = conducts and has no power yet, 2 = powered, 0 = neither (and all round the edge).
; The walk's stack is the Z80's own (page 72 in slot 4), so interrupts must be off.
; HL = the tile, DE = 128, BC = steps left, IX = entries on the stack. Sets pw_msg to 40 if the power runs out.
PWORK       EQU SIM_PAGE + 4
PW_TOP      EQU $8000 + 6100

power_scan: xor a
            ld (pw_msg), a
            nextreg $50, PWORK
            nextreg $51, PWORK + 1
            nextreg $57, SIM_PAGE + 3
            ld hl, 0                ; the edges left and right
            ld b, 128
pw_e1:      ld (hl), a
            inc l
            djnz pw_e1
            ld hl, 121 * 128
            ld b, 128
pw_e2:      ld (hl), a
            inc l
            djnz pw_e2
            ld hl, MAPBASE + 1
            ld de, 128              ; column 1, row 0
            ld b, 120
pw_c1:      push bc
            xor a
            ld (de), a
            inc e
            ld b, 25
pw_c2:      ld a, (hl)              ; CONDBIT (bit 6) to bit 0, four cells a go
            rlca
            rlca
            and 1
            ld (de), a
            inc e
            inc hl
            inc hl
            ld a, (hl)
            rlca
            rlca
            and 1
            ld (de), a
            inc e
            inc hl
            inc hl
            ld a, (hl)
            rlca
            rlca
            and 1
            ld (de), a
            inc e
            inc hl
            inc hl
            ld a, (hl)
            rlca
            rlca
            and 1
            ld (de), a
            inc e
            inc hl
            inc hl
            djnz pw_c2
            xor a
            ld (de), a              ; row 101
            ld a, e                 ; next column: + 128 - 101
            add a, 27
            ld e, a
            jp nc, pw_c3
            inc d
pw_c3:      pop bc
            djnz pw_c1
; the stack MapScan left (x, y pairs) becomes addresses on the Z80's
            ld bc, $243B
            ld a, $54
            out (c), a
            inc b
            in a, (c)
            ld (pw_slot4), a
            nextreg $54, SIM_PAGE + 2
            ld (pw_sp), sp
            ld sp, PW_TOP
            ld ix, (ps_n)
            ld bc, (ps_n)
            ld hl, PSTACK + 2
pw_in:      ld a, b
            or c
            jp z, pw_ready
            dec bc
            ld d, (hl)
            inc hl
            ld a, (hl)
            inc hl
            inc d
            inc a
            srl d                   ; D = x + 1: * 128
            ld e, 0
            rr e
            or e
            ld e, a
            push de
            jp pw_in
pw_ready:   ld bc, (max_power)
            ld de, 128
pw_pop:     ld a, ixh
            or ixl
            jp z, pw_done
            dec ix
            pop hl
            ld a, b
            or c
            jp z, pw_fail
            dec bc
            jp pw_look
; go to HL
pw_move:    ld a, b
            or c
            jp z, pw_fail
            dec bc
            ld (hl), 2
pw_look:    dec l                   ; up, right, down, left
            ld a, (hl)
            rra
            jp c, pw_u1
            inc l
            add hl, de
            ld a, (hl)
            rra
            jp c, pw_r1
            dec h
            add hl, de
            inc l
            ld a, (hl)
            rra
            jp c, pw_d1
            dec l
            dec h
            add hl, de
            ld a, (hl)
            rra
            jp c, pw_move
            jp pw_pop
; up can be taken: is there another?
pw_u1:      inc l
            add hl, de
            ld a, (hl)
            rra
            jp c, pw_2right
            dec h
            add hl, de
            inc l
            ld a, (hl)
            rra
            jp c, pw_2down
            dec l
            dec h
            add hl, de
            ld a, (hl)
            rra
            jp c, pw_2left
            add hl, de
            dec l
            jp pw_move
pw_r1:      dec h
            add hl, de
            inc l
            ld a, (hl)
            rra
            jp c, pw_2down
            dec l
            dec h
            add hl, de
            ld a, (hl)
            rra
            jp c, pw_2left
            inc h
            jp pw_move
pw_d1:      dec l
            dec h
            add hl, de
            ld a, (hl)
            rra
            jp c, pw_2left
            add hl, de
            inc l
            jp pw_move
; two ways: keep this tile for later and take the second
pw_2right:  dec h
            add hl, de
            ld a, ixl
            sub $B6                 ; 2998 entries at most
            ld a, ixh
            sbc a, $0B
            jp nc, pw_kr
            inc ix
            push hl
pw_kr:      add hl, de
            jp pw_move
pw_2down:   dec l
            ld a, ixl
            sub $B6
            ld a, ixh
            sbc a, $0B
            jp nc, pw_kd
            inc ix
            push hl
pw_kd:      inc l
            jp pw_move
pw_2left:   add hl, de
            ld a, ixl
            sub $B6
            ld a, ixh
            sbc a, $0B
            jp nc, pw_kl
            inc ix
            push hl
pw_kl:      dec h
            add hl, de
            jp pw_move
pw_fail:    ld a, 40
            ld (pw_msg), a
            dec bc                  ; num_power comes out as max_power + 1
pw_done:    ld sp, (pw_sp)
            ld (ps_n), ix
            ld hl, (max_power)
            or a
            sbc hl, bc
            ld (num_power), hl
            ld a, (pw_slot4)
            nextreg $54, a
; the bit map from the work map: y * 16 + x / 8
            ld hl, 129
            ld de, 128
            ld ix, POWERMAP
            ld a, 15
pw_g1:      ld (pw_n), a
            push hl
            push ix
            ld b, 100
pw_g2:      push hl
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld a, (hl)              ; bit 1 = powered
            rra
            rra
            rr c
            add hl, de
            ld (ix + 0), c
            pop hl
            inc l
            ld a, ixl
            add a, 16
            ld ixl, a
            jp nc, pw_g3
            inc ixh
pw_g3:      djnz pw_g2
            pop ix
            inc ix
            pop hl                  ; eight columns on: 1024
            ld a, h
            add a, 4
            ld h, a
            ld a, (pw_n)
            dec a
            jp nz, pw_g1
            ret
pw_sp:      dw 0
pw_slot4:   db 0
pw_n:       db 0

; ------------------------------------------------ what the scans share
sim_vars:
cc_x:       db 0
cc_y:       db 0
cc_x2:      db 0
cc_y2:      db 0
res_pop:    dw 0
max_power:  dw 0
ps_n:       dw 0
num_power:  dw 0
pw_msg:     db 0
lv_avg:     db 0
pol_avg:    db 0
crime_avg:  db 0
pol_x:      db 0
pol_y:      db 0
fire_st:    defs 390
fire_rate:  defs 390
police:     defs 390
police_eff: defs 390
com_rate:   defs 390
st_pad:     defs 510
