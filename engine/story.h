/*
 * TOTETE - story.h
 * Stories (gfx/stories.txt, compiled by the tools into build/stories.h):
 * cutscenes, title screens, endings. In the game only if it has stories
 * (USE_STORIES).
 *
 *   story_play (n)   plays story n (ST_NAME in stories.h); the script's
 *                    STORY NAME does it and then, unless it warps, draws
 *                    the room and the HUD again (st_dirty, engine.c)
 *
 * The bytecode (stories [], story_off []): an op a byte, then its bytes:
 *   00 END                      01 CLS
 *   02 TEXT r c attr n chars    03 TYPE r c attr n chars (typed)
 *   04 RUNS n (r c len tile attr) x n
 *   05 WAIT n (frames)          06 KEY              07 SOUND n
 *   08 MOVE r0 c0 r1 c1 delay w h attr tiles [attrs: when attr is 0]
 *   09 STARS n                  0A FLASH r c n s r c n s (until a key)
 *   0B LIVES r c attr           0C STRIPES step tile1 tile2
 *   0D HUD                      0E STRIP r c n attr tiles
 *   0F BYLIVES r c attr k (n s) x k     10 BORDER n
 *   11 CALL story               12 FLAG f v         13 DRAW lo hi (a
 *   screen: ops at stories + lo hi, up to their END)
 *   14 ART r c stream (block art: blk_draw, printer.h)
 * Everything is drawn with put_raw: tiles and colours, no sprites.
 */

#ifdef TARGET_CPC
	#define ST_UPD _sp_UpdateNow
#else
	#define ST_UPD SPUpdateNow
#endif

unsigned char *st_p;
unsigned char st_b [8];                 /* MOVE: r0 c0 r1 c1 delay w h attr */
#define ST_R0 _st_b+0
#define ST_C0 _st_b+1
#define ST_R1 _st_b+2
#define ST_C1 _st_b+3
#define ST_D  _st_b+4
#define ST_W  _st_b+5
#define ST_H  _st_b+6
#define ST_A  _st_b+7
unsigned char *st_tiles, *st_attrs, *st_ap;
unsigned char st_n, st_k, st_d, st_i;
unsigned char st_s [34], st_s2 [34];
unsigned char st_dirty;                 /* a STORY drew over the room     */

void story_play (unsigned char n) {
	st_n = n;
	#asm
			ld  a, (_st_n)
			call st_at
			call st_run
			call ST_UPD
			jp  st_out

		.st_at                          ; st_p = story A
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _story_off
			add hl, de
			ld  e, (hl)
			inc hl
			ld  d, (hl)
		.st_atde                        ; st_p = stories + DE
			ld  hl, _stories
			add hl, de
			ld  (_st_p), hl
			ret

		.st_run                         ; the ops, up to END
			call stb
	#ifdef USE_ART
			cp  0x15
	#else
			cp  0x14
	#endif
			ret nc
			add a, a
			ld  l, a
			ld  h, 0
			ld  de, st_tab
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			ld  de, st_run
			push de
			jp  (hl)
		.st_tab
			defw st_end, st_cls, st_text, st_type, st_runs, st_wait, st_key, st_sound
			defw st_move, st_stars, st_flash, st_lives, st_stripes, st_hud, st_strip, st_bylives
			defw st_border, st_call, st_flag, st_draw
	#ifdef USE_ART
			defw st_art
	#endif

		.st_end
			pop hl                      ; (not back to st_run)
			ret

		.st_cls
			call _spr_hide_all
			ld  a, 0x07
			ld  (_t_attr), a
			jp  _cls_all

		.st_text
			call st_rcs
			jp  _print_str
		.st_type
			call st_rcs
			jp  _type_text

		.st_runs                        ; n x (r c len tile attr)
			call stb
			ld  (_st_k), a
		.st_run1
			call stb3
			ld  (_st_d), a
			call stb
			ld  (_t_tile), a
			call stb
			ld  (_t_attr), a
		.st_rc
			call _put_raw
			ld  hl, _t_col
			inc (hl)
			ld  hl, _st_d
			dec (hl)
			jr  nz, st_rc
			ld  hl, _st_k
			dec (hl)
			jr  nz, st_run1
			ret

		.st_wait
			call stb
			ld  (_wf_n), a
			call ST_UPD
			jp  _wait_frames

		.st_key
			call ST_UPD
			jp  _wait_key

		.st_sound
			call stb
			jp  sfx_a

		.st_move                        ; r0 c0 r1 c1 delay w h attr tiles [attrs]
			ld  hl, (_st_p)
			ld  de, _st_b
			ld  bc, 8
			ldir
			ld  (_st_tiles), hl
			call stwh
			add hl, de
			ld  (_st_attrs), hl
		.st_mv
			ld  a, 1
			call stfig
			call ST_UPD
			ld  a, (ST_D)
			ld  (_wf_n), a
			call _wait_frames
			ld  hl, (ST_R0)             ; L = r0, H = c0
			ld  de, (ST_R1)
			or  a
			sbc hl, de
			jr  z, st_mvend
			xor a
			call stfig
			ld  hl, ST_C0
			ld  a, (ST_C1)
			call stto
			ld  hl, ST_R0
			ld  a, (ST_R1)
			call stto
			jr  st_mv
		.st_mvend
			ld  hl, (_st_attrs)         ; past the tiles (and the colours)
			ld  a, (ST_A)
			or  a
			jr  nz, st_mve
			call stwh
			add hl, de
		.st_mve
			ld  (_st_p), hl
			ret

		.st_stars
			call stb
			ld  (_st_k), a
		.st_st
			call rnd_a
			and 31
			ld  (_t_col), a
			call rnd_a
			and 15
			ld  b, a
			call rnd_a
			and 7
			add a, b
			ld  (_t_row), a             ; (0-22)
			call rnd_a
			and 7
			or  0x40
			ld  (_t_attr), a
			ld  a, 14                   ; a dot
			ld  (_t_tile), a
			call _put_raw
			ld  hl, _st_k
			dec (hl)
			jr  nz, st_st
			ret

		.st_flash                       ; r c n s r c n s, until a key
			call stb
			ld  (ST_R0), a
			call stb
			ld  (ST_C0), a
			call ststr
			ld  hl, _st_s
			ld  de, _st_s2
			ld  bc, 34
			ldir
			call stb
			ld  (ST_R1), a
			call stb
			ld  (ST_C1), a
			call ststr
			ld  a, 6
			ld  (_st_k), a
			ld  a, 255
			ld  (_st_d), a
		.st_fw
			call _any_key
			ld  a, l
			or  a
			jr  nz, st_fw
		.st_fl
			ld  a, (_st_k)
			or  0x40
			ld  (_t_attr), a
			ld  a, (ST_R0)
			ld  (_t_row), a
			ld  a, (ST_C0)
			ld  (_t_col), a
			ld  hl, _st_s2
			ld  (_sp_s), hl
			call _print_str
			ld  a, (ST_R1)
			ld  (_t_row), a
			ld  a, (ST_C1)
			ld  (_t_col), a
			ld  hl, _st_s
			ld  (_sp_s), hl
			call _print_str
			call ST_UPD
			ld  a, (_st_d)
			ld  hl, _st_k
			add a, (hl)
			ld  (hl), a
			or  a
			jr  z, st_fb
			cp  7
			jr  nz, st_fn
		.st_fb
			ld  a, (_st_d)
			neg
			ld  (_st_d), a
		.st_fn
			ld  a, 4
			ld  (_wf_n), a
			call _wait_frames
			call _any_key
			ld  a, l
			or  a
			jr  z, st_fl
			ret

		.st_lives                       ; r c attr
			call stb3
			ld  a, (_life)
			ld  (_t_num), a
			jp  _print_num2

		.st_stripes                     ; step tile1 tile2
			call stb
			ld  (_st_n), a
			call stb
			ld  (_st_k), a
			call stb
			ld  (_st_i), a
			xor a
			ld  (_t_row), a
		.st_sy
			xor a
			ld  (_t_col), a
		.st_sx
			call rnd_a                  ; a paper 0-5, flashing
			and 7
			cp  6
			jr  nc, st_sx
			add a, a
			add a, a
			add a, a
			or  0x80
			ld  (_t_attr), a
			ld  a, (_st_k)
			ld  (_t_tile), a
			call st4
			ld  a, (_st_i)
			ld  (_t_tile), a
			or  a
			jr  nz, st_s2t
			ld  (_t_attr), a            ; (tile 0: nothing, on black)
		.st_s2t
			call st4
			ld  a, (_t_col)
			cp  32
			jr  c, st_sx
			ld  a, (_st_n)
			ld  hl, _t_row
			add a, (hl)
			ld  (hl), a
			cp  22
			jr  c, st_sy
			ret
		.st4                            ; 4 cells of t_tile from t_col
			ld  b, 4
		.st4_l
			push bc
			call _put_raw
			pop bc
			ld  hl, _t_col
			inc (hl)
			djnz st4_l
			ret

		.st_hud
			jp  _hud_draw

		.st_strip                       ; r c n attr tiles
			call stb3
			ld  (_st_k), a
			call stb
			ld  (_t_attr), a
		.st_sl
			call stb
			ld  (_t_tile), a
			call _put_raw
			ld  hl, _t_col
			inc (hl)
			ld  hl, _st_k
			dec (hl)
			jr  nz, st_sl
			ret

		.st_bylives                     ; r c attr k (n s) x k
			call stb3
			call stb
			ld  (_st_k), a
			dec a
			ld  b, a
			ld  a, (_life)              ; the one: lives, or the last
			cp  b
			jr  c, st_bl0
			ld  a, b
		.st_bl0
			ld  (_st_i), a
		.st_bl
			call ststr
			ld  a, (_st_i)
			or  a
			jr  nz, st_bln
			ld  hl, _st_s
			ld  (_sp_s), hl
			call _print_str
		.st_bln
			ld  hl, _st_i
			dec (hl)
			ld  hl, _st_k
			dec (hl)
			jr  nz, st_bl
			ret

		.st_border
			call stb
	#ifndef TARGET_CPC
			out (0xFE), a
	#endif
			ret

		.st_call                        ; another story, and back
			call stb
			ld  hl, (_st_p)
			push hl
			call st_at
		.st_sub
			call st_run
			pop hl
			ld  (_st_p), hl
			ret

		.st_flag                        ; f v
			call stb
			ld  e, a
			call stb
	#ifdef USE_SCRIPT
			ld  d, 0
			ld  hl, _flags
			add hl, de
			ld  (hl), a
	#endif
			ret

	#ifdef USE_ART
		.st_art                         ; r c stream
			call stb
			ld  (_t_row), a
			call stb
			ld  (_t_col), a
			ld  de, _put_raw
			ld  (blk_call + 1), de
			call _blk_draw
			ld  (_st_p), hl
			ret
	#endif

		.st_draw                        ; a screen
			call stb
			ld  e, a
			call stb
			ld  d, a
			ld  hl, (_st_p)
			push hl
			call st_atde
			jr  st_sub

		.stb                            ; A = the next byte
			ld  hl, (_st_p)
			ld  a, (hl)
			inc hl
			ld  (_st_p), hl
			ret
		.stb3                           ; t_row, t_col, t_attr; A = the next
			call stb
			ld  (_t_row), a
			call stb
			ld  (_t_col), a
			call stb
			ld  (_t_attr), a
			ret
		.st_rcs                         ; r c attr n chars: ready to print
			call stb3
			call ststr
			ld  hl, _st_s
			ld  (_sp_s), hl
			ret
		.ststr                          ; n chars into st_s, a 0 after
			call stb
			ld  c, a
			ld  b, 0
			ld  de, _st_s
			or  a
			jr  z, sts_0
			ldir
			ld  (_st_p), hl
		.sts_0
			xor a
			ld  (de), a
			ret
		.stwh                           ; DE = w * h
			ld  a, (ST_W)
			ld  b, a
			ld  a, (ST_H)
			ld  e, a
			xor a
		.st_wh
			add a, e
			djnz st_wh
			ld  e, a
			ld  d, 0
			ret
		.stto                           ; (HL) a step towards A
			cp  (hl)
			ret z
			jr  c, stt_dn
			inc (hl)
			ret
		.stt_dn
			dec (hl)
			ret
		.stfig                          ; the figure drawn (A 1) or rubbed out (A 0)
			ld  (_st_d), a
			ld  hl, (_st_attrs)
			ld  (_st_ap), hl
			ld  hl, (_st_tiles)
			ld  a, (ST_R0)
			ld  (_t_row), a
			ld  a, (ST_H)
			ld  d, a
		.stf_r
			ld  a, (ST_C0)
			ld  (_t_col), a
			ld  a, (ST_W)
			ld  e, a
		.stf_c
			ld  a, (_t_row)
			cp  24
			jr  nc, stf_n
			ld  a, (_t_col)
			cp  32
			jr  nc, stf_n
			ld  a, (_st_d)
			or  a
			ld  a, 0x07
			ld  b, 0
			jr  z, stf_e
			ld  a, (ST_A)
			ld  b, (hl)
			or  a
			jr  nz, stf_e
			push hl
			ld  hl, (_st_ap)
			ld  a, (hl)
			pop hl
		.stf_e
			ld  (_t_attr), a
			ld  a, b
			ld  (_t_tile), a
			push hl
			push de
			call _put_raw
			pop de
			pop hl
		.stf_n
			inc hl
			push hl
			ld  hl, (_st_ap)
			inc hl
			ld  (_st_ap), hl
			pop hl
			ld  a, (_t_col)
			inc a
			ld  (_t_col), a
			dec e
			jr  nz, stf_c
			ld  a, (_t_row)
			inc a
			ld  (_t_row), a
			dec d
			jr  nz, stf_r
			ret
		.st_out
	#endasm
}
