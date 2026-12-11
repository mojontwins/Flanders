/*
 * TOTETE engine - printer.h
 * Everything that draws: tiles, texts, numbers, rooms and the sprites.
 * Inline assembly calling splib2's routines directly (not through their C
 * wrappers). Inputs and outputs are globals (see engine.c).
 *
 *   function        reads                       writes
 *   put_raw         t_row t_col t_attr t_tile   the screen (dlist)
 *   put_tile        t_row t_col t_attr t_tile   the screen, cmap
 *   print_str       sp_s t_row t_col t_attr     t_col (| = next row)
 *   print_num       t_num t_row t_col t_attr    t_col (3 digits)
 *   print_num2      t_num t_row t_col t_attr    t_col (2 digits, 0-99)
 *   cls_area        t_attr                      play area + cmap
 *   room_object     lp (one object)             lp ro_* t_*
 *   room_objects    lp (objects up to FF)       lp ro_* t_*
 *   room_draw       room_n                      lp room_hdr1 + the above
 *   spr_create      s_n                         spr spr_cur
 *   spr_put         s_n s_f s_x s_y             spr_cur spr_on
 *   spr_hide        s_n                         spr_on
 *   spr_colour      s_n s_c                     the sprite's char structs
 *
 * splib2 entry points used, and their registers:
 *   SPPrintAtInv   A row, C column, D attribute, E tile; marks it dirty
 *   SPMoveSprAbs   IX sprite, BC frame displacement, H row, L column,
 *                  D horizontal pixel, E vertical pixel, IY clip
 *   SPCreateSpr    B rows, C type | plane, DE first column -> IX sprite
 *   SPAddColSpr    IX sprite, DE column
 */

#ifndef TARGET_CPC
#asm
		LIB SPPrintAtInv, SPUpdateNow
		LIB SPMoveSprAbs, SPCreateSpr, SPAddColSpr, SPNullSprPtr
#endasm
#endif

/* ====================================================================== */
/* Tiles and texts                                                         */
/* ====================================================================== */

/* tile t_tile at (t_row, t_col) in colour t_attr; cmap untouched.
   Inside: pr_raw (A = tile, colour t_attr) and pr_put (A = tile, B =
   colour), used by the other functions here. */
void put_raw (void) {
	#asm
			ld  a, (_t_tile)
		.pr_raw
			ld  hl, _t_attr
			ld  b, (hl)
		.pr_put
	#ifdef TARGET_CPC
			jp  cpc_pr_put              ; (cpc/cpc.h)
	#else
			ld  e, a
			ld  d, b
			ld  a, (_t_col)
			ld  c, a
			ld  a, (_t_row)
			jp  SPPrintAtInv
	#endif
	#endasm
}

/* a room tile: tile t_tile at (t_row, t_col) in colour t_attr. The colour
   also says what the cell is (gfx/rooms.txt): BRIGHT = solid, FLASH =
   deadly, both = a platform (solid from above only). FLASH isn't shown.
   Tile 255 draws nothing (an invisible wall). gfx/tiles.txt may give the
   tile more (conveyors, crumbling, animated: tprops.h). */
void put_tile (void) {
	#asm
			ld  a, (_t_row)             ; HL = cmap + row * 32 + col
			ld  l, a
			ld  h, 0
			add hl, hl
			add hl, hl
			add hl, hl
			add hl, hl
			add hl, hl
			ld  a, (_t_col)
			ld  e, a
			ld  d, 0
			add hl, de
			ld  de, _cmap
			add hl, de
			ld  a, (_t_attr)
			ld  b, a
			rlca                        ; bit 7 (FLASH) -> bit 1,
			rlca                        ; bit 6 (BRIGHT) -> bit 0
			and 3
	#ifdef HAS_TPROPS
			ld  c, a                    ; and the tile own bits (tprops.h)
			call tp_cell
	#endif
			ld  (hl), a                 ; C_SOLID 1, C_DEADLY 2, C_PLATFORM 3
			res 7, b                    ; FLASH not shown
			ld  a, (_t_tile)
			cp  255
			jp  nz, pr_put
	#endasm
}

/* zero-terminated string at sp_s from (t_row, t_col), colour t_attr; a |
   goes on at the same column of the next row */
unsigned char ps_col;
void print_str (void) {
	#asm
			ld  a, (_t_col)
			ld  (_ps_col), a
		.ps_loop
			ld  hl, (_sp_s)
			ld  a, (hl)
			or  a
			ret z
			inc hl
			ld  (_sp_s), hl
			cp  124                     ; |
			jr  z, ps_nl
			sub 32
			call pr_raw
			ld  hl, _t_col
			inc (hl)
			jr  ps_loop
		.ps_nl
			ld  a, (_ps_col)
			ld  (_t_col), a
			ld  hl, _t_row
			inc (hl)
			jr  ps_loop
	#endasm
}

/* t_num at (t_row, t_col), colour t_attr: print_num 3 digits (0-255),
   print_num2 2 digits (0-99) */
void print_num (void) {
	#asm
			ld  a, (_t_num)
			ld  b, 0                    ; B = hundreds
		.pn_hund
			cp  100
			jr  c, pn_h_ok
			sub 100
			inc b
			jr  pn_hund
		.pn_h_ok
			push af
			ld  a, b
			call pn_digit
			pop af
			jr  pn_two
		.pn_digit                       ; A = a digit
			add a, 16                   ; tile 16 = 0
			call pr_raw
			ld  hl, _t_col
			inc (hl)
			ret
	#endasm
}

void print_num2 (void) {
	#asm
			ld  a, (_t_num)
		.pn_two
			ld  b, 0                    ; B = tens
		.pn_tens
			cp  10
			jr  c, pn_units
			sub 10
			inc b
			jr  pn_tens
		.pn_units
			push af                     ; the units
			ld  a, b
			call pn_digit
			pop af
			jp  pn_digit
	#endasm
}

/* the play area (rows 0-21) blank (tile 0) in colour t_attr, and the
   whole collision map free */
void cls_area (void) {
	#asm
	#ifdef HAS_TPROPS
			call tp_clear
	#endif
			ld  hl, _cmap
			ld  de, _cmap + 1
			ld  bc, 767
			ld  (hl), 0
			ldir
			xor a
			ld  (_t_row), a
		.ca_row
			xor a
			ld  (_t_col), a
		.ca_col
			xor a
			call pr_raw
			ld  hl, _t_col
			inc (hl)
			ld  a, (hl)
			cp  32
			jr  nz, ca_col
			ld  hl, _t_row
			inc (hl)
			ld  a, (hl)
			cp  22
			jr  nz, ca_row
	#endasm
}

/* ====================================================================== */
/* Room objects (gfx/rooms.txt, made with roomed; compact encoding, see    */
/* obj_encode in tools/conv.c). Each object:                               */
/*   X Y TYPE CODE ATTR [X2 Y2]                                            */
/*     TYPE 0                  char: one cell                              */
/*     TYPE 1                  rect: (X,Y)-(X2,Y2) filled with CODE        */
/*     0x80|(W-1)<<3|(H-1)     figure: one W x H figure of the tiles       */
/*                             CODE .. CODE+W*H-1, row by row              */
/*     0x40|(W-1)<<3|(H-1)     pattern: (X,Y)-(X2,Y2) filled with it       */
/*     TYPE 2                  zigzag: (X,Y)-(X2,Y2) filled with CODE and  */
/*                             CODE+1 taking turns, row by row staggered   */
/*   X Y 3 N                   block art: the shared piece N (art_off)     */
/*   X Y 4 STREAM              block art: the piece here (blk_draw)        */
/*   0xFF ends the room.                                                   */
/* ====================================================================== */

unsigned char ro_x, ro_y, ro_x2, ro_y2, ro_w, ro_h, ro_code;
unsigned char ro_i, ro_j, ro_rowcode, ro_zz;

/* fill (ro_x, ro_y)-(ro_x2, ro_y2) with the ro_w x ro_h figure of tiles
   from ro_code (255: nothing drawn), colour t_attr; or, if ro_zz, with
   ro_code and ro_code + 1 taking turns (the zigzag) */
void room_fill (void) {
	#asm
			ld  a, (_ro_y)
			ld  (_t_row), a
			ld  a, (_ro_code)
			ld  (_ro_rowcode), a        ; first tile of the figure row
			xor a
			ld  (_ro_j), a
		.rf_row
			ld  a, (_ro_x)
			ld  (_t_col), a
			xor a
			ld  (_ro_i), a
		.rf_cell
			ld  a, (_ro_zz)
			or  a
			jr  z, rf_figure
			ld  a, (_t_col)             ; zigzag: code + ((column - X +
			ld  hl, _t_row              ; row - Y) AND 1)
			add a, (hl)
			ld  hl, _ro_x
			sub (hl)
			ld  hl, _ro_y
			sub (hl)
			and 1
			ld  hl, _ro_code
			add a, (hl)
			jr  rf_put
		.rf_figure
			ld  a, (_ro_code)
			cp  255
			jr  z, rf_put               ; tile 255 stays 255
			ld  a, (_ro_rowcode)
			ld  hl, _ro_i
			add a, (hl)
		.rf_put
			ld  (_t_tile), a
			call _put_tile
			ld  hl, _ro_i               ; next column of the figure
			inc (hl)
			ld  a, (_ro_w)
			cp  (hl)
			jr  nz, rf_i_ok
			ld  (hl), 0
		.rf_i_ok
			ld  hl, _t_col
			ld  a, (_ro_x2)
			cp  (hl)
			jr  z, rf_row_done
			inc (hl)
			jr  rf_cell
		.rf_row_done
			ld  hl, _ro_j               ; next row of the figure
			inc (hl)
			ld  a, (_ro_h)
			cp  (hl)
			jr  nz, rf_j_ok
			ld  (hl), 0
			ld  a, (_ro_code)
			jr  rf_j_set
		.rf_j_ok
			ld  a, (_ro_w)
			ld  hl, _ro_rowcode
			add a, (hl)
		.rf_j_set
			ld  (_ro_rowcode), a
			ld  hl, _t_row
			ld  a, (_ro_y2)
			cp  (hl)
			ret z
			inc (hl)
			jr  rf_row
	#endasm
}

#ifdef USE_ART
/* block art (gfx/art, the tools' art.c): the BLK stream at HL drawn from
   (t_row, t_col), each cell through blk_call (put_tile in rooms, put_raw
   in stories); HL ends after the stream. Ops: 00nnnnnn skip n+1 cells,
   01nnnnnn n+1 block codes (two a byte) in t_attr, 11nnnnnn the same after
   a new t_attr, 10nnnnnn the last cell n+1 times more, 80 the end. */
unsigned char blk_w, blk_i, blk_x0;
void blk_draw (void) {
	#asm
			ld  a, (hl)                 ; the width
			inc hl
			ld  (_blk_w), a
			xor a
			ld  (_blk_i), a
			ld  a, (_t_col)
			ld  (_blk_x0), a
		.blk_op
			ld  a, (hl)
			inc hl
			cp  $80
			ret z
			ld  c, a
			and $3F
			inc a
			ld  b, a                    ; B = n + 1
			ld  a, c
			and $C0
			jr  z, blk_skip
			cp  $80
			jr  z, blk_rep
			cp  $40
			jr  z, blk_lit
			ld  a, (hl)                 ; a new colour
			inc hl
			ld  (_t_attr), a
		.blk_lit
			ld  e, 0                    ; E = 1: the low nibble is next
		.blk_ll
			ld  a, (hl)
			bit 0, e
			jr  nz, blk_lo
			rrca
			rrca
			rrca
			rrca
			jr  blk_nib
		.blk_lo
			inc hl
		.blk_nib
			and 15
			add a, 152
			ld  (_t_tile), a
			call blk_put
			ld  a, e
			xor 1
			ld  e, a
			djnz blk_ll
			or  a                       ; a high nibble last: its byte done
			jr  z, blk_op
			inc hl
			jr  blk_op
		.blk_rep
			call blk_put
			djnz blk_rep
			jr  blk_op
		.blk_skip
			call blk_adv
			djnz blk_skip
			jr  blk_op
		.blk_put
			push hl
			push de
			push bc
		.blk_call
			call _put_tile              ; (the target: set by the callers)
			pop bc
			pop de
			pop hl
		.blk_adv                        ; the next cell of the piece
			ld  a, (_t_col)
			inc a
			ld  (_t_col), a
			ld  a, (_blk_i)
			inc a
			ld  (_blk_i), a
			push hl
			ld  hl, _blk_w
			cp  (hl)
			pop hl
			ret nz
			xor a
			ld  (_blk_i), a
			ld  a, (_blk_x0)
			ld  (_t_col), a
			ld  a, (_t_row)
			inc a
			ld  (_t_row), a
			ret
	#endasm
}
#endif

/* the object at lp (not the end marker); lp ends after it. The script's
   DRAW uses it too. */
void room_object (void) {
	#asm
			ld  hl, (_lp)
			ld  a, (hl)
			ld  (_ro_x), a
			inc hl
			ld  a, (hl)
			ld  (_ro_y), a
			inc hl
			ld  c, (hl)                 ; C = type
			inc hl
	#ifdef USE_ART
			ld  a, c                    ; 3: a shared piece of art, 4: one here
			cp  3
			jr  z, ro_art
			cp  4
			jr  nz, ro_noart
		.ro_art
			ld  a, (_ro_x)
			ld  (_t_col), a
			ld  a, (_ro_y)
			ld  (_t_row), a
			ld  de, _put_tile
			ld  (blk_call + 1), de
			ld  a, c
			cp  4
			jr  z, ro_art_here
	#ifdef ART_SHARED
			ld  a, (hl)
			inc hl
			ld  (_lp), hl
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _art_off
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			jp  _blk_draw
	#endif
		.ro_art_here
			call _blk_draw
			ld  (_lp), hl
			ret
		.ro_noart
	#endif
			ld  a, (hl)
			ld  (_ro_code), a
			inc hl
			ld  a, (hl)
			ld  (_t_attr), a
			inc hl
			ld  a, 1
			ld  (_ro_w), a
			ld  (_ro_h), a
			xor a
			ld  (_ro_zz), a
			ld  a, c
			cp  2                       ; zigzag: X2 Y2 follow
			jr  nz, ro_notzz
			ld  (_ro_zz), a
			jr  ro_x2y2
		.ro_notzz
			and $C0
			jr  z, ro_simple
			ld  a, c                    ; figure, pattern: W = bits 5-3 + 1,
			rrca                        ; H = bits 2-0 + 1
			rrca
			rrca
			and 7
			inc a
			ld  (_ro_w), a
			ld  a, c
			and 7
			inc a
			ld  (_ro_h), a
			bit 7, c
			jr  z, ro_x2y2              ; pattern: X2 Y2 follow
			jr  ro_one                  ; figure: one copy
		.ro_simple
			ld  a, c
			or  a
			jr  nz, ro_x2y2             ; rect
		.ro_one                         ; char, figure: X2 = X + W - 1...
			ld  a, (_ro_w)
			ld  b, a
			ld  a, (_ro_x)
			add a, b
			dec a
			ld  (_ro_x2), a
			ld  a, (_ro_h)
			ld  b, a
			ld  a, (_ro_y)
			add a, b
			dec a
			ld  (_ro_y2), a
			jr  ro_fill
		.ro_x2y2
			ld  a, (hl)
			ld  (_ro_x2), a
			inc hl
			ld  a, (hl)
			ld  (_ro_y2), a
			inc hl
		.ro_fill
			ld  (_lp), hl
			jp  _room_fill
	#endasm
}

/* draws the objects at lp, up to the end marker; lp ends after it */
void room_objects (void) {
	#asm
		.ro_loop
			ld  hl, (_lp)
			ld  a, (hl)
			cp  $FF
			jr  z, ro_end
			call _room_object
			jr  ro_loop
		.ro_end
			inc hl
			ld  (_lp), hl
	#endasm
}

/* lp = the room A of rooms_data (its header). With COMPRESS_ROOMS, a
   packed room (bit 15 of its rooms_off entry) is unpacked into room_buf
   first (the dictionary lies right before it) and lp points there. */
void room_lp (void) {
	#asm
		.room_lp_a
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _rooms_off
			add hl, de
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			ld  hl, _rooms_data
	#ifdef ROOMS_PACKED
			bit 7, d
			jr  z, rl_raw
			res 7, d
			add hl, de
			ld  de, _room_buf
			call dzx0_standard
			ld  hl, _room_buf
			ld  (_lp), hl
			ret
		.rl_raw
	#endif
			add hl, de
			ld  (_lp), hl
	#endasm
}

#ifdef ROOMS_PACKED
#asm
	; ZX0 decoder by Einar Saukas & Urusergi, "standard" version (68 bytes),
	; https://github.com/einar-saukas/ZX0 (BSD 3-Clause).
	; HL: the packed data, DE: where it goes
	.dzx0_standard
		ld  bc, $ffff
		push bc
		inc bc
		ld  a, $80
	.dzx0s_literals
		call dzx0s_elias
		ldir
		add a, a
		jr  c, dzx0s_new_offset
		call dzx0s_elias
	.dzx0s_copy
		ex  (sp), hl
		push hl
		add hl, de
		ldir
		pop hl
		ex  (sp), hl
		add a, a
		jr  nc, dzx0s_literals
	.dzx0s_new_offset
		pop bc
		ld  c, $fe
		call dzx0s_elias_loop
		inc c
		ret z
		ld  b, c
		ld  c, (hl)
		inc hl
		rr  b
		rr  c
		push bc
		ld  bc, 1
		call nc, dzx0s_elias_backtrack
		inc bc
		jr  dzx0s_copy
	.dzx0s_elias
		inc c
	.dzx0s_elias_loop
		add a, a
		jr  nz, dzx0s_elias_skip
		ld  a, (hl)
		inc hl
		rla
	.dzx0s_elias_skip
		ret c
	.dzx0s_elias_backtrack
		add a, a
		rl  c
		rl  b
		jr  dzx0s_elias_loop
#endasm
#endif

/* room room_n of rooms_data: a blank play area, its backdrop (another room,
   drawn first), its objects. Its header: backdrop (0 none, else room + 1),
   HDR1 (anything: the script reads it). The room is fetched again after
   its backdrop: a packed backdrop takes the same buffer. */
void room_draw (void) {
	#asm
	#if MSPRITES
			call _ms_clear              ; (metasprites: drawn again on it)
	#endif
			ld  a, $07                  ; black paper, white ink
			ld  (_t_attr), a
			call _cls_area
			ld  a, (_room_n)
			call room_lp_a
			ld  hl, (_lp)
			ld  a, (hl)                 ; the backdrop
			inc hl
			ld  b, (hl)                 ; HDR1
			ld  hl, _room_hdr1
			ld  (hl), b
			or  a
			jr  z, rd_objects
			dec a
			call room_lp_a
			call rd_skip_hdr
			call _room_objects
			ld  a, (_room_n)
			call room_lp_a
		.rd_objects
			call rd_skip_hdr
			jp  _room_objects
		.rd_skip_hdr
			ld  hl, (_lp)
			inc hl
			inc hl
			ld  (_lp), hl
			ret
	#endasm
}

#ifndef TARGET_CPC
/* ====================================================================== */
/* Sprites: 0 the player, 1.. the baddies. All 16x16 masked figures in a   */
/* sprite 3 characters tall and 3 wide (the third column of each is        */
/* splib2's null graphic: frames need no blank third column).              */
/* A frame is 96 bytes; sprite_ftab has the address of each.               */
/* ====================================================================== */

struct sp_SS *spr [NSPR];
unsigned char *spr_cur [NSPR];          /* the frame each one shows       */
unsigned char spr_on [NSPR];            /* 1: on screen                   */

/* HL = sprite_ftab [A] (uses DE) */
void frame_addr (void) {
	#asm
		.fr_addr
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _sprite_ftab
			add hl, de
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			ex  de, hl
	#endasm
}

/* sprite s_n shows frame s_f at pixel (s_x, s_y) */
void spr_put (void) {
	#asm
			ld  a, (_s_f)
			call fr_addr
			ex  de, hl                  ; DE = the new frame
			ld  a, (_s_n)
			add a, a
			ld  c, a
			ld  b, 0
			ld  hl, _spr_cur
			add hl, bc
			ld  c, (hl)                 ; BC = the frame it shows
			ld  (hl), e
			inc hl
			ld  b, (hl)
			ld  (hl), d                 ; spr_cur [s_n] = the new one
			ex  de, hl
			and a
			sbc hl, bc
			push hl                     ; the displacement
			ld  a, (_s_n)
			ld  e, a
			ld  d, 0
			ld  hl, _spr_on
			add hl, de
			ld  (hl), 1
			ld  hl, _spr                ; IX = spr [s_n]
			add hl, de
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			push hl
			pop ix
			ld  a, (_s_x)               ; L = column, D = pixel in it
			ld  l, a
			and 7
			ld  d, a
			ld  a, l
			rrca
			rrca
			rrca
			and 31
			ld  l, a
			ld  a, (_s_y)               ; H = row, E = pixel in it
			ld  h, a
			and 7
			ld  e, a
			ld  a, h
			rrca
			rrca
			rrca
			and 31
			ld  h, a
			pop bc
			ld  iy, _clip
			jp  SPMoveSprAbs
	#endasm
}

/* sprite s_n off the screen (column 34) */
void spr_hide (void) {
	#asm
			ld  a, (_s_n)
			ld  e, a
			ld  d, 0
			ld  hl, _spr_on
			add hl, de
			ld  a, (hl)
			or  a
			ret z
			ld  (hl), 0
			ld  hl, _spr
			add hl, de
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			push hl
			pop ix
			ld  bc, 0
			ld  hl, 34                  ; row 0, column 34
			ld  de, 0
			ld  iy, _clip
			jp  SPMoveSprAbs
	#endasm
}

void spr_hide_all (void) {
	for (s_n = 0; s_n < NSPR; ++ s_n) spr_hide ();
}

/* sprite s_n: masked, 3 x 3 characters, showing frame 0 */
void spr_create (void) {
	#asm
			xor a
			call fr_addr
			ex  de, hl                  ; DE = frame 0
			ld  a, (_s_n)
			ld  c, a
			ld  b, 0
			ld  hl, _spr_on
			add hl, bc
			ld  (hl), 0
			ld  hl, _spr_cur
			add hl, bc
			add hl, bc
			ld  (hl), e
			inc hl
			ld  (hl), d
			push de
			ld  b, 3                    ; masked (type 0), plane 1
			ld  c, 1
			call SPCreateSpr            ; IX = the sprite
			push ix
			pop de
			ld  a, (_s_n)
			ld  c, a
			ld  b, 0
			ld  hl, _spr
			add hl, bc
			add hl, bc
			ld  (hl), e
			inc hl
			ld  (hl), d
			pop hl                      ; DE = second column: frame + 48
			ld  de, 48
			add hl, de
			ex  de, hl
			push de
			call SPAddColSpr            ; second column
			pop de
			call SPAddColSpr            ; third (pointed at the null graphic)
			ld  h, (ix+6)               ; HL = first char struct
			ld  l, (ix+7)
			ld  b, 6                    ; skip the first two columns
		.sc_skip
			ld  a, (hl)                 ; next char struct (big endian)
			inc hl
			ld  l, (hl)
			ld  h, a
			djnz sc_skip
			ld  b, 3
			ld  de, SPNullSprPtr
		.sc_null
			push hl
			ld  a, l                    ; graphic pointer at +7
			add a, 7
			ld  l, a
			jr  nc, sc_nc
			inc h
		.sc_nc
			ld  (hl), e
			inc hl
			ld  (hl), d
			pop hl
			ld  a, (hl)
			inc hl
			ld  l, (hl)
			ld  h, a
			djnz sc_null
	#endasm
}

/* sprite s_n in colour s_c: $80 + INK (+ 64 BRIGHT): the ink on the cell's
   paper; 0: the cell's own colours (splib2tc, SPRCOLOUR) */
void spr_colour (void) {
	#asm
			ld  a, (_s_n)
			ld  e, a
			ld  d, 0
			ld  hl, _spr
			add hl, de
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			push hl
			pop ix
			ld  h, (ix+6)               ; HL = first char struct
			ld  l, (ix+7)
			ld  b, 9
			ld  a, (_s_c)
			ld  c, a
		.scol_loop
			push hl
			ld  de, 10                  ; colour at +10
			add hl, de
			ld  (hl), c
			pop hl
			ld  a, (hl)                 ; next char struct (big endian)
			inc hl
			ld  l, (hl)
			ld  h, a
			djnz scol_loop
	#endasm
}
#endif
