/*
 * TOTETE engine - tprops.h
 * What some tiles do, wherever they are drawn (gfx/tiles.txt; the build
 * makes the tables tp_bits, tp_list, tp_frames and tp_crumble from it):
 *
 *   conveyor_left / conveyor_right   standing on it carries the player
 *                  CONVEYOR_SPEED pixels a frame (player.h, pm_conveyor)
 *   crumble        gives way once the player stands on it: its frames,
 *                  CRUMBLE_FRAMES frames each, then nothing (the cell is
 *                  free; what was under it shows: lava, a pit...)
 *   anim           its frames, ANIM_SPEED frames each, over and over
 *
 * put_tile (printer.h) gives the cell the tile own bits in the collision map
 * on top of what its colour says (bits 0-1):
 *   4 conveyor left, 8 conveyor right, 16 crumbling (bits 6-7: which
 *   crumbling tile), 32 animated (it has a place in anim_cells)
 * A room starts with no animated or crumbling cells (cls_area). Redrawing
 * a cell with another tile ends its animation (its bit 5 goes).
 *
 *   tp_cell         put_tile part: A = the cell's bits from its colour
 *   tiles_tick      every frame: the animations, the crumbling cells
 *   pm_crumble      (player.h) the crumbling cells under the feet start
 *
 * config.h: CONVEYOR_SPEED, CRUMBLE_FRAMES, ANIM_SPEED, ANIM_MAX.
 */

#ifdef HAS_TPROPS

#ifndef TARGET_CPC
#asm
		LIB SPScreenStr
#endasm
#endif

#ifdef USE_ANIM
/* an animated cell: row, column, colour, its record in tp_frames (2), the
   frame it shows (0 the tile itself) */
#define AN_SIZE 6
unsigned char anim_cells [ANIM_MAX * AN_SIZE];
unsigned char anim_n, anim_ct;
unsigned char an_attr;
#endif

#ifdef USE_CRUMBLE
/* a crumbling cell: row, column, colour, its record in tp_crumble (2), the
   frame it shows, frames left until the next */
#define CR_SIZE 7
#define CRUMBLE_MAX 8
unsigned char crumble_cells [CRUMBLE_MAX * CR_SIZE];
unsigned char crumble_n;
#endif

/* a new room: nothing animated or crumbling */
void tp_clear (void) {
	#asm
		.tp_clear
	#ifdef USE_ANIM
			xor a
			ld  (_anim_n), a
	#endif
	#ifdef USE_CRUMBLE
			xor a
			ld  (_crumble_n), a
	#endif
	#ifdef USE_PUSH
			xor a
			ld  (_push_ct), a
		#if PUSH_FALL
			ld  (_pf_n), a
		#endif
	#endif
	#endasm
}

void tp_lib (void) {
	#asm
		; HL = cmap + t_row * 32 + t_col (uses DE)
		.tp_cmap
			ld  a, (_t_row)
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
			ret

		; put_tile part: C = the cell bits from its colour, B = the colour,
		; HL = the cell. Returns A = its bits with the tile own; keeps B HL.
		.tp_cell
			push hl
			ld  a, (_t_tile)
			ld  d, a                    ; D = the tile
			and 7
			inc a
			ld  e, a                    ; its bit in tp_bits: 128 >> (t & 7)
			ld  a, d
			rrca
			rrca
			rrca
			and 31
			ld  hl, _tp_bits
			add a, l
			ld  l, a
			jr  nc, tpc_nc
			inc h
		.tpc_nc
			ld  a, (hl)
		.tpc_bit
			rla
			dec e
			jr  nz, tpc_bit
			jr  nc, tpc_none            ; no property: most tiles
			ld  hl, _tp_list
		.tpc_scan
			ld  a, (hl)
			inc hl
			cp  d
			jr  z, tpc_found
			inc hl
			jr  tpc_scan
		.tpc_found
			ld  a, (hl)
			or  c
			ld  c, a
	#ifdef USE_ANIM
			bit 5, a
			jr  z, tpc_none
			push bc
			call anim_add
			pop bc
			jr  nc, tpc_none
			res 5, c                    ; no room left: it stays still
	#endif
		.tpc_none
			pop hl
			ld  a, c
			ret

	#ifdef USE_ANIM
		; the cell (t_row, t_col) shows tile D, colour B, animated: its
		; place in anim_cells (the one it had, or a new one). Carry: full.
		.anim_add
			ld  a, b
			and $7F
			ld  (_an_attr), a
			ld  hl, _tp_frames          ; DE = its record (the tile, N...)
		.aa_rec
			ld  a, (hl)
			cp  d
			jr  z, aa_got
			inc hl
			ld  a, (hl)
			inc a
			add a, l
			ld  l, a
			jr  nc, aa_rec
			inc h
			jr  aa_rec
		.aa_got
			inc hl                      ; DE = its N
			ex  de, hl
			ld  hl, _anim_cells
			ld  a, (_anim_n)
			or  a
			jr  z, aa_new
			ld  b, a
		.aa_look
			ld  a, (_t_row)
			cp  (hl)
			jr  nz, aa_next
			inc hl
			ld  a, (_t_col)
			cp  (hl)
			dec hl
			jr  z, aa_set
		.aa_next
			ld  a, l
			add a, AN_SIZE
			ld  l, a
			jr  nc, aa_nc
			inc h
		.aa_nc
			djnz aa_look
		.aa_new
			ld  a, (_anim_n)
			cp  ANIM_MAX
			ccf
			ret c
			inc a
			ld  (_anim_n), a
		.aa_set
			ld  a, (_t_row)
			ld  (hl), a
			inc hl
			ld  a, (_t_col)
			ld  (hl), a
			inc hl
			ld  a, (_an_attr)
			ld  (hl), a
			inc hl
			ld  (hl), e
			inc hl
			ld  (hl), d
			inc hl
			ld  (hl), 0
			and a
			ret
	#endif

	#ifdef USE_CRUMBLE
		; the crumbling cells under the feet start (the player stands on
		; the map, py a multiple of 8): their bit 4 goes, and each takes a
		; place in crumble_cells
		.pm_crumble
			ld  a, (_p_plat)
			cp  255
			ret nz
			ld  a, (_py)
			ld  b, a
			and 7
			ret nz
			ld  a, b
			rrca
			rrca
			rrca
			and 31
			add a, 2
			cp  22
			ret nc
			ld  (_t_row), a
			ld  a, (_px)
			ld  b, 2
			and 7
			jr  z, pc_two
			inc b
		.pc_two
			ld  a, (_px)
			rrca
			rrca
			rrca
			and 31
			ld  (_t_col), a
		.pc_loop
			push bc
			ld  a, (_t_col)
			cp  32
			jr  nc, pc_next
			call tp_cmap
			bit 4, (hl)
			jr  z, pc_next
			ld  a, (_crumble_n)
			cp  CRUMBLE_MAX
			jr  nc, pc_next             ; full: next frame
			res 4, (hl)
			ld  a, (hl)                 ; DE = its record in tp_crumble
			rlca
			rlca
			and 3
			ld  hl, _tp_crumble
			jr  z, pc_rec
			ld  b, a
		.pc_skip
			ld  a, (hl)
			inc a
			add a, l
			ld  l, a
			jr  nc, pc_snc
			inc h
		.pc_snc
			djnz pc_skip
		.pc_rec
			push hl
	#ifdef TARGET_CPC
			xor a
	#else
			ld  a, (_t_col)             ; its colour: the splib2 display list
			ld  c, a
			ld  a, (_t_row)
			call SPScreenStr            ; D = the colour, E = the tile
			ld  a, d
	#endif
			ld  c, a
			ld  a, (_crumble_n)         ; HL = its place
			ld  l, a
			add a, a
			add a, a
			add a, a
			sub l                       ; * 7
			ld  e, a
			ld  d, 0
			ld  hl, _crumble_n
			inc (hl)
			ld  hl, _crumble_cells
			add hl, de
			ld  a, (_t_row)
			ld  (hl), a
			inc hl
			ld  a, (_t_col)
			ld  (hl), a
			inc hl
			ld  (hl), c
			inc hl
			pop de
			ld  (hl), e
			inc hl
			ld  (hl), d
			inc hl
			ld  (hl), 0                 ; the frame: the tile itself
			inc hl
			ld  (hl), CRUMBLE_FRAMES
	#ifdef SFX_CRUMBLE
			ld  a, SFX_CRUMBLE
			call sfx_a
	#endif
		.pc_next
			ld  hl, _t_col
			inc (hl)
			pop bc
			djnz pc_loop
			ret
	#endif
	#endasm
}

/* every frame: the animations (a step every ANIM_SPEED frames) and the
   crumbling cells */
void tiles_tick (void) {
	#asm
	#ifdef USE_PUSH
			call _push_tick
	#endif
	#ifdef USE_ANIM
			ld  hl, _anim_ct
			dec (hl)
			jp  p, tt_anim_done
			ld  (hl), ANIM_SPEED - 1
			ld  a, (_anim_n)
			or  a
			jr  z, tt_anim_done
			ld  b, a
			ld  hl, _anim_cells
		.tt_anim
			push bc
			ld  a, (hl)
			ld  (_t_row), a
			inc hl
			ld  a, (hl)
			ld  (_t_col), a
			inc hl
			ld  a, (hl)
			ld  (_t_attr), a
			inc hl
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			inc hl                      ; HL = the frame it shows
			push hl
			push de
			call tp_cmap
			bit 5, (hl)
			pop de
			pop hl
			jr  z, tt_anext             ; drawn over: it stops
			ld  a, (de)                 ; the next frame: 0..N
			cp  (hl)
			jr  z, tt_a0
			inc (hl)
			ld  a, (hl)
			add a, e
			ld  e, a
			jr  nc, tt_adraw
			inc d
			jr  tt_adraw
		.tt_a0
			ld  (hl), 0
			dec de                      ; the tile itself
		.tt_adraw
			push hl
			ld  a, (de)
			call pr_raw
			pop hl
		.tt_anext
			inc hl
			pop bc
			djnz tt_anim
		.tt_anim_done
	#endif
	#ifdef USE_CRUMBLE
			ld  a, (_crumble_n)
			or  a
			ret z
			ld  b, a
			ld  ix, _crumble_cells
		.tt_cr
			push bc
			dec (ix+6)
			jr  nz, tt_crnext
			ld  (ix+6), CRUMBLE_FRAMES
			ld  a, (ix+0)
			ld  (_t_row), a
			ld  a, (ix+1)
			ld  (_t_col), a
			ld  l, (ix+3)               ; HL = its record: N, the frames
			ld  h, (ix+4)
			inc (ix+5)
			ld  a, (ix+5)
			cp  (hl)
			jr  z, tt_crframe
			jr  nc, tt_crgone
		.tt_crframe
			add a, l
			ld  l, a
			jr  nc, tt_crnc
			inc h
		.tt_crnc
			ld  a, (ix+2)
			ld  (_t_attr), a
			ld  a, (hl)
			push ix
			call pr_raw
			pop ix
		.tt_crnext
			ld  de, CR_SIZE
			add ix, de
			pop bc
			djnz tt_cr
			ret
		.tt_crgone                      ; gone: the cell free and empty
			call tp_cmap
			ld  (hl), 0
			ld  a, (ix+2)
			and $38                     ; its paper only
			ld  (_t_attr), a
			xor a
			push ix
			call pr_raw
			pop ix
			ld  hl, _crumble_n          ; the last one takes its place
			dec (hl)
			ld  a, (hl)
			ld  l, a
			add a, a
			add a, a
			add a, a
			sub l
			ld  e, a
			ld  d, 0
			ld  hl, _crumble_cells
			add hl, de
			push ix
			pop de
			ld  bc, CR_SIZE
			ldir
			pop bc                      ; this place again: the one moved
			dec b                       ; here (unless it was the last)
			ret z
			jp  tt_cr
	#endif
	#endasm
}

#ifdef USE_PUSH
/* ---------------------------------------------------------------------- */
/* Push blocks (tiles.txt: push TILE): 2x2, TILE top left, +1 top right,   */
/* +2 bottom left, +3 bottom right. Their cells: bits 2-3 both (12) =      */
/* pushable, 64 = its top row, 128 = its left column. The player, on the   */
/* ground with a block's two rows as his own and walking into it, pushes   */
/* it a cell if the two cells beyond are free; then PUSH_DELAY frames      */
/* before the next push. PUSH_FALL: a block with nothing under it falls a  */
/* cell every 4 frames (and the one stacked on it).                         */
/* ---------------------------------------------------------------------- */

unsigned char push_ct, push_at, pu_c, pu_r, pu_d, pu_l, pu_n, pu_f;
unsigned char *pu_p;

/* the block colour: what the screen shows at (pu_c, pu_r) */
void push_attr (void) {
	#ifdef TARGET_CPC
		push_at = 0x47;
	#else
		#asm
			ld  a, (_pu_c)
			ld  c, a
			ld  a, (_pu_r)
			call SPScreenStr
			ld  a, d
			ld  (_push_at), a
		#endasm
	#endif
}

/* the block whose top left is (pu_l, pu_r) drawn there; the cells in
   column pu_c (rows pu_r, pu_r + 1) blank */
void push_draw (void) {
	t_attr = (push_at & 0x38) | 7; t_tile = 0;
	t_col = pu_c; t_row = pu_r; put_tile (); ++ t_row; put_tile ();
	t_attr = push_at;
	t_col = pu_l; t_row = pu_r; t_tile = PUSH_TILE; put_tile ();
	++ t_col; ++ t_tile; put_tile ();
	t_col = pu_l; ++ t_row; ++ t_tile; put_tile ();
	++ t_col; ++ t_tile; put_tile ();
}

#if PUSH_FALL
#define PF_MAX 4
unsigned char pf_col [PF_MAX], pf_row [PF_MAX], pf_at [PF_MAX];
unsigned char pf_n, pf_ct;

/* the block at top left (pu_l, pu_r) may fall: on the list */
void pf_add (void) {
	for (pu_n = 0; pu_n < pf_n; ++ pu_n)
		if (pf_col [pu_n] == pu_l && pf_row [pu_n] == pu_r) return;
	if (pf_n == PF_MAX) return;
	pf_col [pf_n] = pu_l; pf_row [pf_n] = pu_r; pf_at [pf_n] = push_at;
	++ pf_n;
}

/* a block left columns pu_l, pu_l + 1 under row pu_r: the one stacked on
   them, if any, may fall */
void pf_above (void) {
	if (pu_r < 2) return;
	pu_p = cmap + ((pu_r - 1) << 5) + pu_l;
	if ((pu_p [0] & 0xCC) == 0x8C && (pu_p [1] & 0xCC) == 0x0C) {
		pu_r -= 2; pf_add (); pu_r += 2;
	}
}

/* every 4 frames: the blocks on the list fall a cell, or stop */
void pf_tick (void) {
	if (!pf_n) return;
	if (++ pf_ct & 3) return;
	for (pu_f = 0; pu_f < pf_n; ++ pu_f) {
		pu_l = pf_col [pu_f]; pu_r = pf_row [pu_f];
		gi = pu_r + 2;                          /* the row under it */
		gj = 1;                                 /* 1: it stops */
		if (gi <= 21) {
			pu_p = cmap + (gi << 5) + pu_l;
			if (!(pu_p [0] & 3) && !(pu_p [1] & 3)) {
				gj = 0;
				/* the player under it: it waits */
				if (pu_l + 1 >= (px >> 3) && pu_l <= ((px + 15) >> 3) &&
				    gi >= (py >> 3) && gi <= ((py + 15) >> 3)) continue;
				push_at = pf_at [pu_f];
				t_attr = (push_at & 0x38) | 7; t_tile = 0;
				t_row = pu_r; t_col = pu_l; put_tile (); ++ t_col; put_tile ();
				t_attr = push_at;
				t_row = pu_r + 1; t_col = pu_l; t_tile = PUSH_TILE; put_tile ();
				++ t_col; ++ t_tile; put_tile ();
				++ t_row; t_col = pu_l; ++ t_tile; put_tile ();
				++ t_col; ++ t_tile; put_tile ();
				pf_above ();
				pf_row [pu_f] = pu_r + 1;
			}
		}
		if (gj) {
			-- pf_n;                            /* the last one takes its place */
			pf_col [pu_f] = pf_col [pf_n]; pf_row [pu_f] = pf_row [pf_n]; pf_at [pu_f] = pf_at [pf_n];
			-- pu_f;
		}
	}
}
#endif

/* the player walked into something going pu_d (1 right, 255 left): a
   block to push? */
void push_try (void) {
	if (push_ct || (py & 7) || (px & 7)) return;      /* (on a platform too) */
	pu_r = py >> 3;
	if (pu_r > 20) return;
	if (pu_d == 1) {
		pu_c = (px >> 3) + 2;               /* the block left column */
		if (pu_c > 29) return;
		gi = 0xCC; gj = 0x8C; gk = pu_c + 2;
		pu_l = pu_c + 1;
	} else {
		if (px < 24) return;
		pu_c = (px >> 3) - 1;               /* its right column */
		gi = 0x4C; gj = 0x0C; gk = pu_c - 2;
		pu_l = gk;
	}
	pu_p = cmap + (pu_r << 5);
	if ((pu_p [pu_c] & 0xCC) != gi) return;
	if ((pu_p [pu_c + 32] & 0xCC) != gj) return;
	if ((pu_p [gk] & 3) || (pu_p [gk + 32] & 3)) return;
	push_attr ();
	push_draw ();
	push_ct = PUSH_DELAY;
	#ifdef SFX_PUSH
		sfx_play (SFX_PUSH);
	#endif
	#if PUSH_FALL
		pf_add ();                          /* nothing under it now? */
		gw = pu_l;                          /* and the one on top of the */
		pu_l = pu_d == 1 ? pu_c : pu_c - 1; /* columns it left */
		pf_above ();
		pu_l = gw;
	#endif
}

void push_tick (void) {
	if (push_ct) -- push_ct;
	#if PUSH_FALL
		pf_tick ();
	#endif
}
#endif

#else
	#define tp_clear()
	#define tiles_tick()
#endif
