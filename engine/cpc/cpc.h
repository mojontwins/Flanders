/*
 * TOTETE engine - cpc/cpc.h
 * The Amstrad CPC under the engine: what splib2 and the beeper do on the
 * Spectrum. Mode 0 (16 pens), a 64-byte screen of 32 x 24 characters at
 * C000 (CRTC R1 = 32, R6 = 24) drawn by cpcdirty (TOTETE's build: a
 * 32 x 22 cell viewport, rows 22-23 straight to the screen). The game is
 * the same: it works in Spectrum pixels; sprites go at x / 2.
 *
 *   tiles      4 x 8 pixels (2 bytes x 8 lines), the patterns at 9000
 *              (cpcdirty's CD_PAT); the attribute byte only says what a
 *              cell is (solid, deadly), never its colours
 *   sprites    8 x 16, pen 0 see-through (no mask of their own)
 *   sound      the WYZ player (cpc/wyz.h): the effects, the title song
 *
 * Memory: 0400- the program; WYZ_SONG_BUFFER-8FFF the song;
 * 9000-BBBF cpcdirty; BBC0 the sprite list (NSPR x 16); BC40-BFFF the
 * stack; C000-FFFF the screen.
 *
 * Interrupts: 300 a second (6 a 50 Hz frame). The ISR counts them for
 * cpcdirty (cd_intc), finds the first of each frame by the VSYNC, ticks
 * isrc at the 3rd (when the flush must start) and plays the music at
 * the 1st.
 */

#define CD_MODE_N0
#define CD_NSPR         NSPR
#define CD_SPR_LIST     0xBBC0
#define CD_VPX          0
#define CD_VPY          0
#define CD_SCRW         64
#include "cpcdirty.h"

#asm
		LIB cd_init_n0, cd_sprites_n0, cd_flush, cd_set_cell, cd_put_char_raw
		LIB cd_pal_n0, cd_intc, cpc_TestKeyboard
#endasm

#undef BORDER_COLOUR                    /* the CPC's: a pen */
#define BORDER_COLOUR   CPC_BORDER

#define WYZ_FX_CHANNEL  2               /* the effects take channel C (wyz.h) */

unsigned char isrc;                     /* 50 Hz ticks (at the 3rd interrupt) */
unsigned char *cpc_p;
unsigned char int_n;                    /* the interrupt of this frame, 1-6 */

/* ====================================================================== */
/* The ISR                                                                 */
/* ====================================================================== */

extern void cpc_isr (void);
#asm
	._cpc_isr
		push af
		push bc
		push de
		push hl
		push ix
		push iy
		ld  hl, cd_intc
		inc (hl)
		ld  hl, _int_n
		ld  b, $F5                  ; VSYNC (PPI port B bit 0): the 1st one
		in  a, (c)
		rra
		jr  nc, ci_novs
		ld  (hl), 0
	.ci_novs
		inc (hl)
		ld  a, (hl)
		cp  7                       ; (a VSYNC missed)
		jr  c, ci_ok
		ld  (hl), 1
		ld  a, 1
	.ci_ok
		cp  3
		jr  nz, ci_n3
		ld  hl, _isrc
		inc (hl)
		jr  ci_out
	.ci_n3
		cp  1
		jr  nz, ci_out
		ld  a, (_isr_player_on)
		or  a
		call nz, WYZ_PLAYER_ISR
	.ci_out
		pop iy
		pop ix
		pop hl
		pop de
		pop bc
		pop af
		ei
		ret
#endasm

/* ====================================================================== */
/* Timing                                                                  */
/* ====================================================================== */

/* a 50th of a second: 6 interrupts */
void sfx_halt (void) {
	#asm
			ld  b, 6
		.sh_loop
			halt
			djnz sh_loop
	#endasm
}

/* the game's pace is set where the screen is updated (sp_UpdateNow) */
void wait_frame (void) {
}

unsigned char wf_n;
void wait_frames (void) {
	while (wf_n --) sfx_halt ();
}

/* ====================================================================== */
/* Keys (KC_* in assets.h: (0x40 | matrix line) << 8 | bit) and the        */
/* joystick (line 9: up jump, down long jump / down, fire 1 action)        */
/* ====================================================================== */

unsigned char k_left, k_right, k_hi, k_lo, k_fire, k_fire_new, k_fire_old;

/* A = the keys of matrix line A (0x40 | n) pressed (1 bits) */
#define KEY_ROW(kc) ((kc) >> 8)
#define KEY_BIT(kc) ((kc) & 255)

unsigned char __FASTCALL__ kb_line (unsigned char l) {
	#asm
			ld  a, l
			call cpc_TestKeyboard
			ld  l, a
			ld  h, 0
	#endasm
}

void keys_init (void) {
}

void read_keys (void) {
	k_left = (kb_line (KEY_ROW (KC_LEFT)) & KEY_BIT (KC_LEFT)) ? 1 : 0;
	k_right = (kb_line (KEY_ROW (KC_RIGHT)) & KEY_BIT (KC_RIGHT)) ? 1 : 0;
	k_hi = (kb_line (KEY_ROW (KC_JUMP)) & KEY_BIT (KC_JUMP)) ? 1 : 0;
	#if KC_JUMP2
		k_lo = (kb_line (KEY_ROW (KC_JUMP2)) & KEY_BIT (KC_JUMP2)) ? 1 : 0;
	#else
		k_lo = 0;
	#endif
	k_fire = (kb_line (KEY_ROW (KC_FIRE)) & KEY_BIT (KC_FIRE)) ? 1 : 0;
	gi = kb_line (0x49);                    /* the joystick */
	if (gi & 0x04) k_left = 1;
	if (gi & 0x08) k_right = 1;
	if (gi & 0x01) k_hi = 1;
	#if PLAYER_MODE == 1 || (PLAYER_MODE == 3 && JUMP_KEYS == 2)
		if (gi & 0x02) k_lo = 1;
	#endif
	if (gi & 0x30) k_fire = 1;
	if (k_left && k_right) k_left = k_right = 0;
	k_fire_new = k_fire && !k_fire_old;
	k_fire_old = k_fire;
}

unsigned char any_key (void) {
	for (gk = 0x40; gk < 0x4A; ++ gk) if (kb_line (gk)) return 1;
	return 0;
}

void wait_key (void) {
	while (any_key ()) sfx_halt ();
	while (!any_key ()) sfx_halt ();
}

/* ====================================================================== */
/* The screen                                                              */
/* ====================================================================== */

/* the border in pen c's colour (the Spectrum's sp_Border) */
void __FASTCALL__ sp_Border (unsigned char c) {
	#asm
			ld  a, l
			and 15
			ld  e, a
			ld  d, 0
			ld  hl, _cpc_inks
			add hl, de
			ld  a, (hl)
			or  $40
			ld  bc, $7F10
			out (c), c
			out (c), a
	#endasm
}

/* the sprite pass, then, right after the 3rd interrupt of a new frame
   (at least 2 frames after the last update: 25 fps), the flush */
void sp_UpdateNow (void) {
	#asm
		.SPUpdateNow
			call cd_sprites_n0
		.un_loop
			ld  a, (_isrc)
			ld  b, a
		.un_wait
			ld  a, (_isrc)
			cp  b
			jr  z, un_wait
			cp  2
			jr  c, un_loop
			xor a
			ld  (_isrc), a
			jp  cd_flush
	#endasm
}

/* ====================================================================== */
/* Tiles and sprites for printer.h                                         */
/* ====================================================================== */

/* pr_put: tile A at (t_row, t_col); B (the colour) is ignored. Rows 0-21
   are the viewport (drawn at the next update), 22-23 go to the screen. */
void cpc_put_lib (void) {
	#asm
		.cpc_pr_put
			ld  e, a
			ld  a, (_t_col)
			ld  b, a
			ld  a, (_t_row)
			ld  c, a
			cp  22
			ld  a, e
			jp  c, cd_set_cell
			jp  cd_put_char_raw
	#endasm
}

/* sprite s_n (0 the player) shows frame s_f at (s_x, s_y): Spectrum
   pixels, so x / 2 */
void spr_put (void) {
	#asm
			ld  a, (_s_f)               ; DE = the frame
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _sprite_ftab
			add hl, de
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			ld  a, (_s_n)               ; HL = the record
			add a, a
			add a, a
			add a, a
			add a, a
			ld  l, a
			ld  h, 0
			ld  bc, CD_SPR_LIST
			add hl, bc
			ld  (hl), e
			inc hl
			ld  (hl), d
			ld  de, 7
			add hl, de
			ld  a, (_s_x)
			srl a
			ld  (hl), a
			inc hl
			ld  a, (_s_y)
			ld  (hl), a
	#endasm
}

void spr_hide (void) {
	#asm
			ld  a, (_s_n)
			add a, a
			add a, a
			add a, a
			add a, a
			ld  l, a
			ld  h, 0
			ld  bc, CD_SPR_LIST
			add hl, bc
			ld  de, _spr_empty
			ld  (hl), e
			inc hl
			ld  (hl), d
	#endasm
}

void spr_hide_all (void) {
	for (s_n = 0; s_n < NSPR; ++ s_n) spr_hide ();
}

void spr_create (void) {
	spr_hide ();
}

/* the sprites take their colours from their pixels */
void spr_colour (void) {
}

/* the machine: firmware off, mode 0, the screen, palette, patterns,
   cpcdirty, the ISR */
void cpc_init (void) {
	#asm
			di
			ld  bc, $7F8C               ; mode 0, ROMs off
			out (c), c
			ld  hl, cpc_crtc            ; R1 = 32 R2 = 42 R6 = 24 R7 = 30, C000
			ld  d, 0
		.cin_crtc
			ld  a, (hl)
			inc hl
			cp  255
			jr  z, cin_crtc_ok
			ld  b, $BC
			out (c), a
			ld  a, (hl)
			inc hl
			ld  b, $BD
			out (c), a
			jr  cin_crtc
		.cin_crtc_ok
			ld  hl, $C000               ; the screen blank
			ld  de, $C001
			ld  bc, $3FFF
			ld  (hl), 0
			ldir
			ld  hl, $9000               ; the patterns: none yet
			ld  de, $9001
			ld  bc, $0FFF
			ld  (hl), 0
			ldir
			ld  a, $C3                  ; IM 1: RST 38 -> the ISR
			ld  ($38), a
			ld  hl, _cpc_isr
			ld  ($39), hl
			im  1
			jr  cin_go
		.cpc_crtc
			defb 1, 32, 2, 42, 6, 24, 7, 30, 12, $30, 13, 0, 255
		.cin_go
	#endasm
	gp = tiles;                             /* the tiles in use, at CD_PAT */
	for (gi = 0; gi < NTILES_USED; ++ gi) {
		gw = tiles_idx [gi];
		cpc_p = (unsigned char *) ((gw << 4) + 0x9000);
		for (gj = 0; gj < 16; ++ gj) cpc_p [gj] = gp [gj];
		gp += 16;
	}
	for (s_n = 0; s_n < NSPR; ++ s_n) spr_hide ();   /* every sprite hidden */
	cd_init_n0 (spr_empty);
	cd_pal_n0 (cpc_inks);
	#asm
			ei
	#endasm
}

/* ====================================================================== */
/* Sound: the WYZ player (cpc/wyz.h, at the end)                           */
/* ====================================================================== */

unsigned char sfx_cur;                  /* the priority of the effect playing */

/* effect n (SFX_*), unless a more important one is playing */
void __FASTCALL__ sfx_play (unsigned char n) {
	#asm
			ld  a, l
			ld  e, a
			ld  d, 0
			ld  hl, _sfx_prio
			add hl, de
			ld  c, (hl)                 ; C = its priority
			di
			ld  a, (INTERR)
			bit 3, a                    ; an effect playing?
			jr  z, sp_go
			ld  a, (_sfx_cur)
			cp  c
			jr  z, sp_go
			jr  nc, sp_out              ; it is more important
		.sp_go
			ld  a, c
			ld  (_sfx_cur), a
			ld  a, e
			ld  b, WYZ_FX_CHANNEL
			call INICIA_EFECTO
		.sp_out
			ei
	#endasm
}

void sfx_stop (void) {
	#asm
			di
			ld  hl, INTERR
			res 3, (hl)
			ei
	#endasm
}

unsigned char sfx_busy (void) {
	#asm
			ld  a, (INTERR)
			and 8
			ld  l, a
			ld  h, 0
	#endasm
}

void sfx_play_wait (unsigned char n) {
	sfx_play (n);
	while (sfx_busy ()) sfx_halt ();
}

/* the title song until a key, then the silent one (the effects need a
   song playing) */
void title_music (void) {
	#ifdef HAS_TITLE_SONG
		wyz_play_music (0);
		wait_key ();
		wyz_play_music (1);
	#else
		wait_key ();
	#endif
}
