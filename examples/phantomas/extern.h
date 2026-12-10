/*
 * Phantomas: la coleccion - extern.h
 * The script's EXTERN n runs do_extern_action (n).
 *   0  ENTERING GAME: %GAME (flag 0) = the game chosen in the menu, and
 *      the player in that game's ink
 *   1  Luna, the white square: the password, typed (ENTER ends it):
 *      flag 3 (%PASSWORD) = 1 right, 2 wrong
 *   2  el bosque de los canutos (ENTERING ANY, rooms of HDR1 7): draws
 *      the room's logs, stones, trunks and walls (bq_draw, below)
 */

unsigned char *pw_word = "ESTETOSCOPIO";
unsigned char pw_buf [14];
unsigned char *pw_ask = "CLAVE:";
unsigned char *pw_blank = "                ";
/* the keyboard's half-rows (port FEFE, FDFE... 7FFE), 5 keys each */
unsigned char *pw_keys = "#ZXCVASDFGQWERT1234509876POIUY\rLKJH #MNB";
unsigned char pw_k, pw_n, pw_r, pw_b, pw_last;

/* the letter held now (0: none) */
unsigned char pw_read (void) {
	for (pw_r = 0; pw_r < 8; ++ pw_r) {
		pw_b = ~inport (((0xFF ^ (1 << pw_r)) << 8) | 0xFE) & 0x1F;
		for (pw_k = 0; pw_k < 5; ++ pw_k)
			if (pw_b & (1 << pw_k)) return pw_keys [pw_r * 5 + pw_k];
	}
	return 0;
}


/* ---- el bosque de los canutos (design/bosque/PLAN.md)
   16 rooms, bq_00..bq_15 (4x4, room bq_00 = map room BQ_FIRST), all on
   the design bq. Each has a 16-bit word (bq_words):
     bits 4-7   the middle band's 4 slots (row 10), 1 a log 8 wide, 0 a
                2x2 stone in the middle of the slot; each slot 1 row up,
                level or down at random (the edge slots by the edge, from
                the ROM at $3700 + edge, so neighbours meet level)
     bits 8-11  the floor (row 20), the same (on the bottom row of the
                map, spikes either side of its stones)
     bits 12-15 trunks 2x9: columns 7 and 23, rows 2-10 and 11-19 (clear
                of the top band and the floor: you come through those)
   The top band (row 0) is the floor of the room above (logs on the top
   row of the map). Under a stone, two stepping stones 4 rows apart lead up
   through the gap beside it. Walls on the left and right of the map (open
   at rows 18-19 in bq_15: the way in from v2_08). Sometimes a log of the
   middle band with a log above it holds a pool. Logs, trunks and walls
   are solid, stones are platforms. The random picks are bytes of the ROM
   from $3000 + room * 256, so a room always looks the same. */
#define BQ_FIRST 52

unsigned int bq_words [] = {
	0x8870, 0x2F60, 0x4FE0, 0x83B0,
	0x1EE0, 0x09F0, 0x81F0, 0x2E70,
	0xD820, 0xB700, 0x7EC0, 0x0D70,
	0x19E0, 0xAB30, 0x09E0, 0x2D70
};

void bq_draw (void) {
	#asm
		ld  a, (_room)
		sub BQ_FIRST
		cp  16
		ret nc
		ld  (bq_s), a
		add a, $30                  ; the ROM bytes: from $3000 + room * 256
		ld  (bq_rp + 1), a
		xor a
		ld  (_ro_zz), a
		ld  a, (bq_s)
		call bq_word
		ld  a, e                    ; bq_m: the top band, middle, floor
		rrca
		rrca
		rrca
		rrca
		and 15
		ld  (bq_m + 1), a
		ld  a, d
		and 15
		ld  (bq_m + 2), a
		xor d
		rrca
		rrca
		rrca
		rrca
		ld  (bq_col), a
		ld  a, 15                   ; the top band: logs on the top row,
		ld  (bq_m), a               ; else the floor of the room above
		ld  a, (bq_s)
		sub 4
		jr  c, bq_tp
		call bq_word
		ld  a, d
		and 15
		ld  (bq_m), a
	.bq_tp
		ld  hl, bq_off              ; the middle slots: -1, 0, 1
		ld  b, 4
	.bq_ol
		push hl
		call bq_rnd
		and 3
		ld  hl, bq_offt
		call bq_idx
		pop hl
		ld  (hl), a
		inc hl
		djnz bq_ol
		ld  a, (bq_s)               ; the edge slots: by the edge they share
		call bq_eoff                ; with the next room (edge s left of
		ld  (bq_off), a             ; room s, s + 1 right of it), so they
		ld  a, (bq_s)               ; meet level
		inc a
		call bq_eoff
		ld  (bq_off + 3), a

		ld  hl, bq_kj               ; k = band, j = slot
		ld  (hl), 0
	.bq_lk
		ld  hl, bq_kj + 1
		ld  (hl), 0
	.bq_lj
		ld  a, (bq_kj)
		or  a
		jr  z, bq_band
		ld  hl, bq_m - 1            ; a stone above: stepping stones
		call bq_idx
		call bq_bit
		jr  c, bq_band
		ld  hl, bq_kj               ; the upper one 2 rows under the band
		dec (hl)                    ; above, the lower one 4 rows lower
		call bq_srow
		ld  hl, bq_kj
		inc (hl)
		add a, 2
		ld  (bq_ru), a
		ld  a, (bq_kj + 1)          ; upper: under the gap away from the
		cp  2                       ; edge (column 5 of slots 0-1, 1 of 2-3)
		ld  a, 5
		jr  c, bq_x
		ld  a, 1
	.bq_x
		ld  (bq_x2), a
		ld  a, 192
		call bq_colour
		ld  a, (bq_ru)
		ld  h, a
		call bq_slotc
		ld  hl, bq_x2
		add a, (hl)
		ld  l, a
		ld  a, (bq_ru)
		ld  h, a
		ld  a, 3
		call bq_piece
		call bq_rnd                 ; lower: the same column or 1 inwards
		rrca
		ld  a, (bq_x2)
		jr  nc, bq_x1
		cp  1
		ld  a, 2
		jr  z, bq_x1
		ld  a, 4
	.bq_x1
		ld  e, a
		call bq_slotc
		add a, e
		ld  l, a
		ld  a, (bq_ru)
		add a, 4
		ld  h, a
		ld  a, 3
		call bq_piece

	.bq_band
		call bq_srow
		ld  h, a
		call bq_slotc
		ld  l, a
		push hl
		ld  hl, bq_m
		ld  a, (bq_kj)
		call bq_idx
		call bq_bit
		pop hl
		jr  nc, bq_bstone
		push hl
		ld  a, 64                   ; a log
		call bq_colour
		pop hl
		xor a
		call bq_piece
		jr  bq_bn
	.bq_bstone
		push hl
		ld  a, 192                  ; a 2x2 stone
		call bq_colour
		pop hl
		inc l
		inc l
		inc l
		call bq_stone
		ld  a, (bq_kj)              ; the bottom of the map: spikes
		cp  2
		jr  nz, bq_bn
		ld  a, (bq_s)
		cp  12
		jr  c, bq_bn
		ld  a, 134
		ld  (_t_attr), a
		call bq_slotc
		ld  l, a
		ld  h, 21
		push hl
		ld  a, 4
		call bq_piece
		pop hl
		ld  a, l
		add a, 5
		ld  l, a
		ld  a, 4
		call bq_piece
	.bq_bn
		ld  hl, bq_kj + 1
		inc (hl)
		ld  a, (hl)
		cp  4
		jp  c, bq_lj
		dec hl
		inc (hl)
		ld  a, (hl)
		cp  3
		jp  c, bq_lk

		ld  a, (bq_m)               ; a pool, sometimes: a middle log
		ld  hl, bq_m + 1            ; with a log above
		and (hl)
		jr  z, bq_np
		ld  e, a
		call bq_rnd                 ; a slot at random: a pool if it can
		and 3
		ld  (bq_kj + 1), a
		ld  a, e
		call bq_bit
		jr  nc, bq_np
		ld  a, 1
		ld  (bq_kj), a
		call bq_srow
		ld  h, a
		call bq_slotc
		inc a
		ld  l, a
		ld  a, 141
		ld  (_t_attr), a
		ld  a, 5
		call bq_piece
	.bq_np

		ld  hl, bq_kj + 1           ; the trunks
		ld  (hl), 0
	.bq_tl
		ld  a, (bq_col)
		call bq_bit
		jr  nc, bq_tn
		ld  a, 64
		call bq_colour
		ld  a, (bq_kj + 1)
		ld  l, 7
		rrca
		jr  nc, bq_t1
		ld  l, 23
	.bq_t1
		ld  h, 2
		rrca
		jr  nc, bq_t2
		ld  h, 11
	.bq_t2
		ld  a, 6
		call bq_piece
	.bq_tn
		ld  hl, bq_kj + 1
		inc (hl)
		ld  a, (hl)
		cp  4
		jr  c, bq_tl

		ld  a, 64                   ; the walls: stones ab/cd, 22 rows
		call bq_colour              ; (18 in bq_15: the way in below)
		ld  hl, 0
		ld  a, (bq_s)
		and 3
		ld  a, 7
		jp  z, bq_piece
		ld  a, (bq_s)
		cp  15
		ld  l, 30
		ld  a, 8
		jp  z, bq_piece
		ld  a, (bq_s)
		and 3
		cp  3
		ret nz
		ld  a, 7
		jp  bq_piece

	; a 2x2 stone at (H, L): ab/cd or ef/gh
	.bq_stone
		push hl
		call bq_rnd
		pop hl
		and 1
		inc a
		jp  bq_piece

	; A = the height (-1, 0, 1) of the middle band at edge A
	.bq_eoff
		ld  l, a
		ld  h, $37
		ld  a, (hl)
		and 3
		ld  hl, bq_offt
		jp  bq_idx

	; DE = the word of room A
	.bq_word
		add a, a
		ld  hl, _bq_words
		call bq_idx
		ld  e, a
		inc hl
		ld  d, (hl)
		ret

	; A = (HL + A); HL that address
	.bq_idx
		ld  e, a
		ld  d, 0
		add hl, de
		ld  a, (hl)
		ret

	; carry = bit j of A
	.bq_bit
		ld  hl, bq_kj + 1
		ld  b, (hl)
		inc b
	.bq_bb
		rrca
		djnz bq_bb
		ret

	; A = the next byte of the ROM
	.bq_rnd
		ld  hl, (bq_rp)
		inc hl
		ld  (bq_rp), hl
		ld  a, (hl)
		xor l
		ret

	; t_attr = A + a colour (2 3 5 6) as paper (the tiles are inverse)
	.bq_colour
		ld  c, a
		call bq_rnd
		and 3
		ld  b, a
		srl a
		add a, b
		add a, 2
		add a, a
		add a, a
		add a, a
		add a, c
		ld  (_t_attr), a
		ret

	; A = the row of slot j of band k
	.bq_srow
		ld  a, (bq_kj)
		or  a
		ret z
		cp  2
		ld  a, 20
		ret z
		ld  hl, bq_off
		ld  a, (bq_kj + 1)
		call bq_idx
		add a, 10
		ret

	; A = the first column of slot j
	.bq_slotc
		ld  a, (bq_kj + 1)
		add a, a
		add a, a
		add a, a
		ret

	; piece A (bq_ptab) at (H, L), colour t_attr, by the room drawer
	.bq_piece
		push hl
		ld  e, a
		add a, a
		add a, a
		add a, e
		ld  hl, bq_ptab
		call bq_idx
		ld  (_ro_code), a
		inc hl
		ld  a, (hl)
		ld  (_ro_w), a
		inc hl
		ld  a, (hl)
		ld  (_ro_h), a
		inc hl
		ld  c, (hl)
		inc hl
		ld  b, (hl)
		pop hl
		ld  a, l
		ld  (_ro_x), a
		add a, c
		dec a
		ld  (_ro_x2), a
		ld  a, h
		ld  (_ro_y), a
		add a, b
		dec a
		ld  (_ro_y2), a
		jp  _room_fill

	; the pieces: first tile, figure w, h, size w, h
	.bq_ptab
		defb 96, 4, 2, 8, 2         ; 0 a log: ijkl/mnop twice
		defb 208, 2, 2, 2, 2        ; 1 a stone ab/cd
		defb 212, 2, 2, 2, 2        ; 2 a stone ef/gh
		defb 208, 2, 1, 2, 1        ; 3 a stepping stone (ab)
		defb 118, 1, 1, 3, 1        ; 4 spikes
		defb 81, 1, 1, 6, 1         ; 5 a pool
		defb 216, 2, 2, 2, 9        ; 6 a trunk: qr/st
		defb 208, 2, 2, 2, 22       ; 7 a wall
		defb 208, 2, 2, 2, 18       ; 8 the wall of bq_15
	.bq_offt  defb 255, 0, 1, 0
	.bq_s     defb 0
	.bq_m     defb 0, 0, 0          ; the slots: top band, middle, floor
	.bq_col   defb 0
	.bq_off   defb 0, 0, 0, 0
	.bq_kj    defb 0, 0
	.bq_ru    defb 0
	.bq_x2    defb 0
	.bq_rp    defb 0, 0
	#endasm
}

void do_extern_action (unsigned char n) {
	if (n == 0) {
		flags [0] = ph_game;
		s_n = 0; s_c = 0x80 | ph_inks [ph_game]; spr_colour ();
	} else if (n == 1) {
		spr_hide_all ();
		t_attr = 0x47;
		for (t_row = 9; t_row < 13; ++ t_row) { t_col = 8; sp_s = pw_blank; print_str (); }
		t_row = 10; t_col = 9; sp_s = pw_ask; print_str ();
		sp_UpdateNow ();
		pw_n = 0; pw_last = 1;
		while (1) {
			wait_frame ();
			pw_k = pw_read ();
			if (pw_k == pw_last) continue;
			pw_last = pw_k;
			if (pw_k == '\r') break;
			if (pw_k < 'A' || pw_k > 'Z' || pw_n == 12) continue;
			pw_buf [pw_n ++] = pw_k; pw_buf [pw_n] = 0;
			t_attr = 0x46; t_row = 11; t_col = 10; sp_s = pw_buf; print_str ();
			sp_UpdateNow ();
		}
		flags [3] = 2;
		pw_buf [pw_n] = 0;
		for (pw_k = 0; pw_word [pw_k] == pw_buf [pw_k]; ++ pw_k)
			if (!pw_word [pw_k]) { flags [3] = 1; break; }
	} else if (n == 2) bq_draw ();
}
