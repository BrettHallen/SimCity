; SimCity - Spectrum Next prototype: a scenario's map on Layer 2, scrolled.
; Keys: Q A O P scroll, 1-8 scenario.   zxbasm --zxnext
;
; Slots: 0 tile page | 1 unused (ROM) | 2-4 the map (24,000 bytes at 4000h)
;        5-6 this program (A000h-DFFFh) | 7 Layer 2 window
; Pages: 20-29 Layer 2, 30-37 tiles, 38 palette, 40-63 eight maps (3 each)
;
; Layer 2 is a 320x256 torus of 40x32 tiles: map tile (x,y) is always drawn at
; tile (x mod 40, y mod 32). Scrolling draws one column or row, then moves the
; hardware scroll.

L2_BANK     EQU 10
L2_PAGE     EQU 20
TILE_PAGE   EQU 30
PAL_PAGE    EQU 38
MAP_PAGE    EQU 40
MAPBASE     EQU $4000
MAX_X       EQU 80
MAX_Y       EQU 68

            org $A000
start:
            di
            ld sp, $DE00
            nextreg $07, 3              ; 28 MHz
            xor a
            out ($FE), a
            nextreg $68, $80            ; ULA off
            nextreg $4A, 0              ; black behind
            nextreg $14, $E3            ; see-through colour (the converter never uses it)
            nextreg $15, 0
            nextreg $70, $10            ; Layer 2 320x256, 256 colours
            nextreg $12, L2_BANK
            nextreg $1C, 1
            nextreg $18, 0
            nextreg $18, 159
            nextreg $18, 0
            nextreg $18, 255
            nextreg $43, $10            ; Layer 2 palette 1
            nextreg $40, 0
            nextreg $50, PAL_PAGE
            ld hl, 0
            ld bc, 512
pal_loop:   ld a, (hl)
            inc hl
            nextreg $44, a
            dec bc
            ld a, b
            or c
            jp nz, pal_loop
            ld a, 1
            call load_map
            ld bc, $123B
            ld a, 2
            out (c), a                  ; Layer 2 on

main_loop:
            call wait_frame
frame_start:
            ld hl, frame
            inc (hl)
            bit 0, (hl)
            call nz, scroll_x
            ld hl, frame
            bit 0, (hl)
            call z, scroll_y
            call set_scroll
frame_end:
            ld bc, $F7FE                ; 1-5
            in a, (c)
            cpl
            and $1F
            ld e, 1
            jp nz, pick
            ld bc, $EFFE                ; 0 9 8 7 6, bit 4 = 6
            in a, (c)
            cpl
            ld e, 6
            bit 4, a
            jp nz, pick_e
            inc e
            bit 3, a
            jp nz, pick_e
            inc e
            bit 2, a
            jp nz, pick_e
            xor a
            ld (held), a
            jp main_loop
pick:       rrca
            jp c, pick_e
            inc e
            jp pick
pick_e:     ld a, (held)
            cp e
            jp z, main_loop
            ld a, e
            ld (held), a
            call load_map
            jp main_loop

; wait for line 224: just below the 256 visible lines
wait_frame: ld bc, $243B
            ld a, $1F
            out (c), a
            inc b
wf1:        in a, (c)
            cp 224
            jp z, wf1
wf2:        in a, (c)
            cp 224
            jp nz, wf2
            ret

; A = scenario 1-8: page its map in, go to the middle, draw everything
load_map:   dec a
            ld e, a
            add a, a
            add a, e
            add a, MAP_PAGE
            nextreg $52, a
            inc a
            nextreg $53, a
            inc a
            nextreg $54, a
            ld hl, $2228                ; camera (40, 34)
            ld (cam_x), hl
full_draw:  ld a, (cam_x)
            ld b, 40
fd_col:     push bc
            push af
            call draw_col
            pop af
            inc a
            pop bc
            djnz fd_col
full_done:
set_scroll: ld a, (cam_x)               ; (x mod 40) * 8, nine bits
            call mod40
            ld h, 0
            ld l, a
            add hl, hl
            add hl, hl
            add hl, hl
            ld a, l
            nextreg $16, a
            ld a, h
            nextreg $71, a
            ld a, (cam_y)
            and 31
            add a, a
            add a, a
            add a, a
            nextreg $17, a
            ret

scroll_x:   ld bc, $DFFE                ; P O ...: bit 0 P, bit 1 O
            in a, (c)
            bit 0, a
            jp nz, sx_left
            ld a, (cam_x)
            cp MAX_X
            ret z
            inc a
            ld (cam_x), a
            add a, 39
            jp draw_col
sx_left:    bit 1, a
            ret nz
            ld a, (cam_x)
            or a
            ret z
            dec a
            ld (cam_x), a
            jp draw_col

scroll_y:   ld bc, $FDFE                ; A = bit 0
            in a, (c)
            bit 0, a
            jp nz, sy_up
            ld a, (cam_y)
            cp MAX_Y
            ret z
            inc a
            ld (cam_y), a
            add a, 31
            jp draw_row
sy_up:      ld bc, $FBFE                ; Q = bit 0
            in a, (c)
            bit 0, a
            ret nz
            ld a, (cam_y)
            or a
            ret z
            dec a
            ld (cam_y), a
            jp draw_row

mod40:      cp 40
            ret c
            sub 40
            jp mod40

; A = map x: the 32 visible cells of that column
draw_col:   ld c, a
            call mod40
            ld (tx), a
            ld a, (cam_y)
            ld b, a
            and 31
            ld (ty), a
            call cell_addr
            ld b, 32
dc_loop:    push bc
            call draw_tile
            ld hl, (cell)
            inc hl
            inc hl
            ld (cell), hl
            ld a, (ty)
            inc a
            and 31
            ld (ty), a
            pop bc
            djnz dc_loop
            ret

; A = map y: the 40 visible cells of that row
draw_row:   ld b, a
            and 31
            ld (ty), a
            ld a, (cam_x)
            ld c, a
            call mod40
            ld (tx), a
            call cell_addr
            ld b, 40
dr_loop:    push bc
            call draw_tile
            ld hl, (cell)
            ld de, 200
            add hl, de
            ld (cell), hl
            ld a, (tx)
            inc a
            cp 40
            jp c, dr_ok
            xor a
dr_ok:      ld (tx), a
            pop bc
            djnz dr_loop
            ret

; C = map x, B = map y: (cell) = its address
cell_addr:  ld d, c
            ld e, 200
            mul d, e
            ld h, 0
            ld l, b
            add hl, hl
            add hl, de
            ld de, MAPBASE
            add hl, de
            ld (cell), hl
            ret

draw_tile:  ld hl, (cell)
            ld e, (hl)
            inc hl
            ld a, (hl)
            and 3
            ld d, a
            jp nz, dt_num
            ld a, e
            cp 4                        ; CHANNEL is drawn as RIVER
            jp nz, dt_num
            ld e, 2
dt_num:     ld a, e
            rlca
            ld a, d
            rla                         ; tile / 128
            add a, TILE_PAGE
            nextreg $50, a
            ld a, e
            and 127
            ld h, a
            ld l, 0
            srl h
            rr l
            srl h
            rr l                        ; HL = (tile and 127) * 64
            ld a, (tx)
            ld c, a
            srl a
            srl a
            add a, L2_PAGE
            nextreg $57, a
            ld a, c
            and 3
            add a, a
            add a, a
            add a, a
            or $E0
            ld d, a
            ld a, (ty)
            add a, a
            add a, a
            add a, a
            ld e, a
            ld ixl, a
            call dt_c1
            call dt_c1
            call dt_c1
            call dt_c1
            call dt_c1
            call dt_c1
            call dt_c1
dt_c1:      ldi                         ; 8 pixels down one column
            ldi
            ldi
            ldi
            ldi
            ldi
            ldi
            ld a, (hl)
            ld (de), a
            inc hl
            ld e, ixl
            inc d
            ret

; ---- timing samples for the feasibility doc (hand-written Z80; the test harness calls them)
; one 5-point smooth of 60x50 bytes, 8000h -> 4000h, interior cells
bench_smooth:
            ld hl, $8000 + 51
            ld de, $4000 + 51
            ld b, 58
bs_col:     push bc
            ld b, 48
bs_cell:    push bc
            push de
            ld e, (hl)
            ld d, 0
            push hl
            dec hl
            ld a, (hl)
            inc hl
            inc hl
            add a, (hl)
            jp nc, bs_1
            inc d
bs_1:       add a, e
            jp nc, bs_2
            inc d
bs_2:       ld e, a
            ld bc, 49
            add hl, bc
            ld a, (hl)
            or a
            ld bc, $FF9C
            add hl, bc
            add a, (hl)
            jp nc, bs_3
            inc d
bs_3:       add a, e
            jp nc, bs_4
            inc d
bs_4:       srl d
            rra
            srl d
            rra
            pop hl
            inc hl
            pop de
            ld (de), a
            inc de
            pop bc
            djnz bs_cell
            inc hl
            inc hl
            inc de
            inc de
            pop bc
            dec b
            jp nz, bs_col
            ret
; walk all 12,000 cells and sort each into "nothing" or "has a handler"
bench_scan: ld hl, MAPBASE
            ld bc, 12000
            ld de, 0
bn_cell:    ld a, (hl)
            inc hl
            or (hl)
            jp z, bn_next
            ld a, (hl)
            and 3
            jp nz, bn_work
            dec hl
            ld a, (hl)
            inc hl
            cp 48
            jp c, bn_next
bn_work:    inc de
bn_next:    inc hl
            dec bc
            ld a, b
            or c
            jp nz, bn_cell
            ret

cam_x:      db 0
cam_y:      db 0
frame:      db 0
held:       db 0
tx:         db 0
ty:         db 0
cell:       dw 0
code_end:
