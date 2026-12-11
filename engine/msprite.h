/*
 * TOTETE engine - msprite.h
 * Metasprites: big "sprites" made of background tiles, for a game's own
 * C / assembly (extern.h, user.h). Each keeps the cells it covers and
 * puts them back when it moves or goes, as splib2's GetTiles / PutTiles
 * do. In the game only if config.h sets MSPRITES (how many, 1-8).
 * Spectrum only.
 *
 * A frame (and the buffer under a metasprite) is w x h cells, row by row,
 * two bytes a cell: its colour, then its tile (as splib2's display list).
 * A frame cell of colour 0xFF is see-through (what is under it shows).
 * With ms_col (n) set, its frames are tiles only, one byte a cell, all in
 * that colour, and tile 0 is see-through.
 *
 * For metasprite n (0 to MSPRITES - 1), the game sets (these are
 * macros: ms_x (n) = 4; and so on):
 *     ms_w (n), ms_h (n)    its size in cells (while it is hidden)
 *     ms_bg (n)             a buffer of w * h * 2 bytes for what it covers
 *     ms_ink (n)            1: only the frame's INK; the paper and BRIGHT
 *                           of what is under it stay (no square holes)
 *     ms_x (n), ms_y (n)    where its top left cell goes (it must fit on
 *                           the screen: columns 0-31, rows 0-23)
 *     ms_frame (n)          the frame it shows
 *     ms_col (n)            0: frames of colour + tile; else this colour
 *                           for tile-only frames (it may change, as the
 *                           frame does: a hurt fighter in red)
 *     ms_on (n)             1: shown
 * and then ms_update () makes the screen so; sp_UpdateNow () (or the
 * game's frame) shows it. Only metasprites that changed are redrawn, with
 * any they overlap (the higher n goes on top).
 *
 *     ms_clear ()           the screen was redrawn under them: forget what
 *                           they covered, and draw them again at the next
 *                           ms_update () (room_draw calls it)
 *     ms_cells ()           the low level: ms_op 0 copies the cells of the
 *                           screen at (ms_r, ms_c), ms_cw x ms_ch, to ms_p
 *                           (a frame grabbed from a drawn screen, too);
 *                           1 puts them back; 2 draws a frame (see-through
 *                           cells); 3 the same, ink only; 4 and 5: the same
 *                           for a tile-only frame in colour ms_colv
 *
 * The engine's own sprites (the player, the baddies) go over them. They
 * draw nothing in the collision map: a metasprite is only seen, never
 * touched; the game checks its own hits. Cells under one that the engine
 * changes (animated tiles, crumbling, DRAW) come back as they were when
 * it moves. About 500 bytes of code and 18 a metasprite.
 */

#ifndef TARGET_CPC

#asm
		LIB SPScreenStr
#endasm

/* a record of MS_REC bytes each */
#define MS_REC   18
#define MS_X     0
#define MS_Y     1
#define MS_W     2
#define MS_H     3
#define MS_ON    4
#define MS_INK   5
#define MS_FR    6                      /* (2) the frame                  */
#define MS_BG    8                      /* (2) what it covers             */
#define MS_DX    10                     /* how it is drawn now: where,    */
#define MS_DY    11
#define MS_DRAWN 12                     /* if, and                        */
#define MS_DF    14                     /* (2) with which frame           */
#define MS_CHG   13                     /* (ms_update: to redraw)         */
#define MS_COL   16                     /* tile-only frames in this colour */
#define MS_DC    17                     /* (the colour it is drawn in)    */
unsigned char ms_t [MSPRITES * MS_REC];
#define ms_x(n)     ms_t [(n) * MS_REC + MS_X]
#define ms_y(n)     ms_t [(n) * MS_REC + MS_Y]
#define ms_w(n)     ms_t [(n) * MS_REC + MS_W]
#define ms_h(n)     ms_t [(n) * MS_REC + MS_H]
#define ms_on(n)    ms_t [(n) * MS_REC + MS_ON]
#define ms_ink(n)   ms_t [(n) * MS_REC + MS_INK]
#define ms_frame(n) (* (unsigned char **) (ms_t + (n) * MS_REC + MS_FR))
#define ms_bg(n)    (* (unsigned char **) (ms_t + (n) * MS_REC + MS_BG))
#define ms_col(n)   ms_t [(n) * MS_REC + MS_COL]

unsigned char ms_r, ms_c, ms_cw, ms_ch, ms_op, ms_colv, ms_j, ms_n, ms_more;
unsigned char *ms_p;
void ms_cells (void) {
	#asm
			ld  a, (_ms_r)
			ld  (_t_row), a
			ld  a, (_ms_ch)
			ld  (_ms_n), a
		.msc_row
			ld  a, (_ms_c)
			ld  (_t_col), a
			ld  a, (_ms_cw)
			ld  (_ms_j), a
		.msc_col
			ld  a, (_t_col)
			ld  c, a
			ld  a, (_t_row)
			call SPScreenStr            ; D = its colour, E = its tile
			ld  hl, (_ms_p)
			ld  a, (_ms_op)
			or  a
			jr  nz, msc_put
			ld  (hl), d                 ; 0: kept
			inc hl
			ld  (hl), e
			jr  msc_next
		.msc_put
			cp  4
			jr  c, msc_pair
			ld  a, (hl)                 ; 4, 5: a tile; 0 is see-through
			or  a
			jr  z, msc_next
			ld  a, (_ms_colv)
			ld  b, a
			jr  msc_mix
		.msc_pair
			ld  b, (hl)                 ; B = the colour
			inc hl
			cp  2
			jr  c, msc_w                ; 1: put back as it was
			inc b                       ; 0xFF: see-through
			jr  z, msc_next
			dec b
		.msc_mix
			ld  a, (_ms_op)             ; 3, 5: this ink on what is under it
			rra
			jr  nc, msc_w
			ld  a, d
			and 0xF8
			ld  c, a
			ld  a, b
			and 7
			or  c
			ld  b, a
		.msc_w
			ld  a, (hl)
			push hl
			call pr_put
			pop hl
		.msc_next
			inc hl
			ld  (_ms_p), hl
			ld  hl, _t_col
			inc (hl)
			ld  hl, _ms_j
			dec (hl)
			jr  nz, msc_col
			ld  hl, _t_row
			inc (hl)
			ld  hl, _ms_n
			dec (hl)
			jr  nz, msc_row
	#endasm
}

/* the screen was drawn again under them */
void ms_clear (void) {
	#asm
			ld  hl, _ms_t + MS_DRAWN
			ld  de, MS_REC
			ld  b, MSPRITES
		.mscl
			ld  (hl), d
			add hl, de
			djnz mscl
	#endasm
}

void ms_update (void) {
	#asm
			ld  ix, _ms_t               ; what changed: shown or not, where,
			ld  b, MSPRITES             ; the frame
		.msu_1
			ld  a, (ix+MS_ON)
			cp  (ix+MS_DRAWN)
			jr  nz, msu_c1
			or  a
			jr  z, msu_c0
			ld  a, (ix+MS_X)
			cp  (ix+MS_DX)
			jr  nz, msu_c1
			ld  a, (ix+MS_Y)
			cp  (ix+MS_DY)
			jr  nz, msu_c1
			ld  a, (ix+MS_FR)
			cp  (ix+MS_DF)
			jr  nz, msu_c1
			ld  a, (ix+MS_FR+1)
			cp  (ix+MS_DF+1)
			jr  nz, msu_c1
			ld  a, (ix+MS_COL)
			cp  (ix+MS_DC)
			jr  nz, msu_c1
		.msu_c0
			xor a
			jr  msu_c2
		.msu_c1
			ld  a, 1
		.msu_c2
			ld  (ix+MS_CHG), a
			ld  de, MS_REC
			add ix, de
			djnz msu_1

		.msu_again                      ; and those they touch, where they
			xor a                       ; were or go (ms_more: one found)
			ld  (_ms_more), a
			ld  ix, _ms_t
			ld  b, MSPRITES
		.msu_i
			ld  a, (ix+MS_CHG)
			or  a
			jr  z, msu_in
			push bc
			ld  iy, _ms_t
			ld  b, MSPRITES
		.msu_k
			ld  a, (iy+MS_CHG)
			or  a
			jr  nz, msu_kn
			ld  a, (iy+MS_DRAWN)
			or  a
			jr  z, msu_kn
			ld  a, (ix+MS_DRAWN)
			or  a
			jr  z, msu_k1
			ld  d, (ix+MS_DX)
			ld  e, (ix+MS_DY)
			call msu_meets
			jr  c, msu_hit
		.msu_k1
			ld  a, (ix+MS_ON)
			or  a
			jr  z, msu_kn
			ld  d, (ix+MS_X)
			ld  e, (ix+MS_Y)
			call msu_meets
			jr  nc, msu_kn
		.msu_hit
			ld  (iy+MS_CHG), 1
			ld  a, 1
			ld  (_ms_more), a
		.msu_kn
			ld  de, MS_REC
			add iy, de
			djnz msu_k
			pop bc
		.msu_in
			ld  de, MS_REC
			add ix, de
			djnz msu_i
			ld  a, (_ms_more)
			or  a
			jr  nz, msu_again

			ld  ix, _ms_t + (MSPRITES - 1) * MS_REC    ; rubbed out, the top one first
			ld  b, MSPRITES
		.msu_r
			ld  a, (ix+MS_CHG)
			and (ix+MS_DRAWN)
			jr  z, msu_rn
			ld  a, 1
			ld  (_ms_op), a
			ld  a, (ix+MS_DX)
			ld  (_ms_c), a
			ld  a, (ix+MS_DY)
			ld  l, (ix+MS_BG)
			ld  h, (ix+MS_BG+1)
			call msu_one
			ld  (ix+MS_DRAWN), 0
		.msu_rn
			ld  de, -MS_REC
			add ix, de
			djnz msu_r

			ld  ix, _ms_t               ; and drawn, the bottom one first:
			ld  b, MSPRITES             ; what it covers kept, its frame
		.msu_d
			ld  a, (ix+MS_CHG)
			and (ix+MS_ON)
			jr  z, msu_dn
			xor a
			ld  (_ms_op), a
			ld  a, (ix+MS_X)
			ld  (_ms_c), a
			ld  (ix+MS_DX), a
			ld  a, (ix+MS_Y)
			ld  (ix+MS_DY), a
			ld  l, (ix+MS_BG)
			ld  h, (ix+MS_BG+1)
			call msu_one
			ld  a, (ix+MS_COL)          ; the frame: 2 + ink, + 2 tile only
			ld  (ix+MS_DC), a
			ld  (_ms_colv), a
			or  a
			ld  a, (ix+MS_INK)
			jr  z, msu_d1
			add a, 2
		.msu_d1
			add a, 2
			ld  (_ms_op), a
			ld  a, (ix+MS_DY)
			ld  l, (ix+MS_FR)
			ld  h, (ix+MS_FR+1)
			ld  (ix+MS_DF), l
			ld  (ix+MS_DF+1), h
			call msu_one
			ld  (ix+MS_DRAWN), 1
		.msu_dn
			ld  de, MS_REC
			add ix, de
			djnz msu_d
			ret

		.msu_one                        ; ms_cells for IX: row A, ms_c, HL
			ld  (_ms_r), a
			ld  (_ms_p), hl
			ld  a, (ix+MS_W)
			ld  (_ms_cw), a
			ld  a, (ix+MS_H)
			ld  (_ms_ch), a
			push bc
			push ix
			call _ms_cells
			pop ix
			pop bc
			ret

		.msu_meets                      ; IY as drawn on IX at D, E: carry
			ld  a, (iy+MS_DX)           ; D < its x + w
			add a, (iy+MS_W)
			ld  h, a
			ld  a, d
			cp  h
			ret nc
			ld  a, d                    ; its x < D + w
			add a, (ix+MS_W)
			ld  h, a
			ld  a, (iy+MS_DX)
			cp  h
			ret nc
			ld  a, (iy+MS_DY)           ; E < its y + h
			add a, (iy+MS_H)
			ld  h, a
			ld  a, e
			cp  h
			ret nc
			ld  a, e                    ; its y < E + h
			add a, (ix+MS_H)
			ld  h, a
			ld  a, (iy+MS_DY)
			cp  h
	#endasm
}

#endif
