/*
 * TOTETE engine (Time, Objects, Triggers, Enemies, Traps, Exit)
 * A small flip-screen game engine for the ZX Spectrum 48K, grown from
 * pheng2 (the Phantomas compilation's engine, itself pheng by the Mojon
 * Twins, 2013). z88dk classic (sccz80) + splib2tc (tile mode, coloured
 * masked sprites).
 *
 * A game is a folder: config.h, gfx/ (tiles, sprites, rooms, map,
 * script), title.h, ending.h, hud.h, user.h. The tools (tools/totete)
 * make build/build_cfg.h and build/assets.h from it, then compile this
 * file with the game's folder in the include path.
 *
 * Code style: mojon-c-style (tabs; preprocessor and #asm indented as
 * code). No locals, no parameters: globals. Hot paths in assembly.
 *
 * Memory map (48K)
 *   24200 - ...     this binary: code, splib2, data, the display list
 *   ...   - AD_FREE stack (grows down)
 *   AD_FREE-$EFFF   splib2 block memory (NUMBLOCKS * 15)
 *   $F000 - $F100   IM2 vector table
 *   $F1F1 - $F1FF   generic ISR
 *   $F200 - $FFFF   splib2 horizontal rotation tables
 */

#include "build_cfg.h"
#include <spritepack.h>
#include "config.h"

/* collision map cells (put_tile in printer.h) */
#define C_SOLID         1
#define C_DEADLY        2
#define C_PLATFORM      3

#include "assets.h"

/* a room of map.txt: rooms_data index, exits L R U D, flags, baddies */
#define R_ROOM          0
#define R_EXITS         1
#define R_FLAGS         5
#define R_ENEMIES       6
#define RF_FLY          1

/* defaults for options a config.h may leave out */
#ifndef DAMAGE_MODE
	#define DAMAGE_MODE     1
#endif
#ifndef ON_HIT
	#define ON_HIT          1
#endif
#ifndef FLICKER_FRAMES
	#define FLICKER_FRAMES  50
#endif
#ifndef TURN_FIRST
	#define TURN_FIRST      1
#endif
#ifndef AIR_CONTROL
	#define AIR_CONTROL     0
#endif
#ifndef AIR_SPEED
	#define AIR_SPEED       1
#endif
#ifndef FALL_KILLS
	#define FALL_KILLS      0
#endif
#ifndef WALK_SPEED
	#define WALK_SPEED      2
#endif
#ifndef FLY_SPEED
	#define FLY_SPEED       2
#endif
#ifndef BORDER_COLOUR
	#define BORDER_COLOUR   0
#endif
#ifndef KEY_JUMP2
	#define KEY_JUMP2       0
#endif

/* ====================================================================== */
/* splib2 housekeeping                                                     */
/* ====================================================================== */

void *my_malloc (uint bytes) { return sp_BlockAlloc (0); }
void *u_malloc = my_malloc;
void *u_free = sp_FreeBlock;

unsigned char isrc;                     /* interrupts since the last frame */

/* ISR hook: splib2 needs two spare bytes before it */
extern void isr (void);
#asm
		defw 0
	._isr
		ld  hl, _isrc
		inc (hl)
		ret
#endasm

/* the sprites' clipping rectangle (IY for SPMoveSprAbs): the play area */
extern unsigned char clip [];
#asm
	._clip
		defb 0, 22, 0, 32
#endasm

/* ====================================================================== */
/* Globals instead of locals and parameters                                */
/*   drawing (printer.h) ... t_* sp_s s_* lp ro_*                          */
/*   player (player.h) ..... p* cm_* exit_dir dead                         */
/*   enemies.h ............. en [] en_* rnd_seed                           */
/*   script.h .............. sc_*                                          */
/*   game level ............ gi gj gk gw gp                                */
/* ====================================================================== */

unsigned char gi, gj, gk;
unsigned int  gw;
unsigned char *gp;

unsigned char t_row, t_col, t_attr, t_tile, t_num;
unsigned char *lp;
unsigned char *sp_s;
unsigned char s_n, s_f, s_x, s_y, s_c;

unsigned char cmap [768];               /* the room's collision map       */

unsigned char life;                     /* lives, or energy               */
unsigned char room;                     /* the room of map.txt (NPANT)    */
unsigned char room_n;                   /* its room in rooms_data         */
unsigned char *room_p;                  /* its entry in the map           */
unsigned char room_fly, room_hdr1;
unsigned char ex_l, ex_r, ex_u, ex_d;   /* exits: rooms, 255 none         */
unsigned char exit_dir;                 /* 1 L 2 R 3 U 4 D, 0 none        */
unsigned char dead, won, over, hit, touch, flicker;
unsigned char frame_ct;

/* the baddie touched last (EN_T, EN_X, EN_Y in the script) */
unsigned char en_t, en_x, en_y;

/* the player (player.h) */
unsigned char px, py, pstate, pfacing, pframe, pfr;
unsigned char pjt, pfi, pvx, pkpress, pfall;
unsigned char *ptab;
unsigned char p_plat;                   /* the platform it stands on      */
/* where it came into the room: it comes back there after dying */
unsigned char o_px, o_py, o_pstate, o_pfacing, o_pjt, o_pfi, o_pvx;
unsigned char *o_ptab;

/* ====================================================================== */
/* Low level                                                               */
/* ====================================================================== */

unsigned char __FASTCALL__ inport (unsigned int port) {
	#asm
			ld  b, h
			ld  c, l
			in  a, (c)
			ld  l, a
			ld  h, 0
	#endasm
}

/* 25 fps: two interrupts since the last call */
void wait_frame (void) {
	while (isrc < 2);
	isrc = 0;
}

unsigned char wf_n;
void wait_frames (void) {
	isrc = 0;
	while (isrc < wf_n);
	isrc = 0;
}

/* keys (config.h KEY_*), Sinclair 6 7 9 8 0 and Kempston as config.h says:
   k_left k_right, k_hi (KEY_JUMP), k_lo (KEY_JUMP2), k_fire (and
   k_fire_new on the frame it is pressed) */
unsigned char k_left, k_right, k_hi, k_lo, k_fire, k_fire_new, k_fire_old;
unsigned int kc_left, kc_right, kc_jump, kc_jump2, kc_fire;

void keys_init (void) {
	kc_left = sp_LookupKey (KEY_LEFT);
	kc_right = sp_LookupKey (KEY_RIGHT);
	kc_jump = sp_LookupKey (KEY_JUMP);
	#if KEY_JUMP2
		kc_jump2 = sp_LookupKey (KEY_JUMP2);
	#endif
	kc_fire = sp_LookupKey (KEY_FIRE);
}

void read_keys (void) {
	k_left = sp_KeyPressed (kc_left) ? 1 : 0;
	k_right = sp_KeyPressed (kc_right) ? 1 : 0;
	k_hi = sp_KeyPressed (kc_jump) ? 1 : 0;
	#if KEY_JUMP2
		k_lo = sp_KeyPressed (kc_jump2) ? 1 : 0;
	#else
		k_lo = 0;
	#endif
	k_fire = sp_KeyPressed (kc_fire) ? 1 : 0;
	#if SINCLAIR
		gi = ~inport (0xEFFE);                  /* 0 9 8 7 6 */
		if (gi & 0x10) k_left = 1;
		if (gi & 0x08) k_right = 1;
		if (gi & 0x02) k_hi = 1;
		#if PLAYER_MODE == 1
			if (gi & 0x04) k_lo = 1;
		#endif
		if (gi & 0x01) k_fire = 1;
	#endif
	#if KEMPSTON
		gi = inport (31);
		if (!(gi & 0xE0)) {                     /* a Kempston is there */
			if (gi & 0x01) k_right = 1;
			if (gi & 0x02) k_left = 1;
			if (gi & 0x08) k_hi = 1;
			#if PLAYER_MODE == 1
				if (gi & 0x04) k_lo = 1;
			#endif
			if (gi & 0x10) k_fire = 1;
		}
	#endif
	if (k_left && k_right) k_left = k_right = 0;
	k_fire_new = k_fire && !k_fire_old;
	k_fire_old = k_fire;
}

unsigned char any_key (void) {
	return ((inport (0x00FE) & 0x1F) != 0x1F);
}

/* wait for a key (after the keys are released) */
void wait_key (void) {
	while (any_key ());
	while (!any_key ());
}

/* ====================================================================== */
/* Sound: beeper sweeps. sfx_n (set by anyone during the frame) is played  */
/* at the end of the frame: 1 jump, 2 land, 3 die, 4 pick up, 5 door,      */
/* 6 win, 7 tick, 8 splash, 9 zap; the script's SOUND n plays any.         */
/* ====================================================================== */

unsigned char sfx_n;
/* per effect: length (half periods), first period, change a half period */
unsigned char sfx_tab [] = {
	0, 0, 0,
	24, 40, 254,        /* 1 jump: up      */
	6, 120, 0,          /* 2 land: a thud  */
	120, 20, 2,         /* 3 die: down     */
	30, 60, 254,        /* 4 pick up       */
	40, 100, 0,         /* 5 door          */
	200, 90, 255,       /* 6 win           */
	4, 30, 0,           /* 7 tick          */
	16, 30, 3,          /* 8 splash        */
	10, 12, 1           /* 9 zap           */
};
#define NSFX 9

void sfx (void) {
	#asm
			ld  a, (_sfx_n)
			or  a
			ret z
			cp  NSFX + 1
			jr  c, sfx_ok
			xor a
			ld  (_sfx_n), a
			ret
		.sfx_ok
			ld  e, a
			add a, a
			add a, e
			ld  e, a
			ld  d, 0
			ld  hl, _sfx_tab
			add hl, de
			ld  b, (hl)                 ; B = half periods
			inc hl
			ld  c, (hl)                 ; C = period
			inc hl
			ld  e, (hl)                 ; E = its change
			xor a
			ld  (_sfx_n), a
			di
			ld  d, BORDER_COLOUR        ; D = the speaker bit + the border
		.sfx_half
			ld  a, d
			xor 16
			ld  d, a
			out ($FE), a
			ld  a, c
		.sfx_wait
			push af
			pop af
			dec a
			jr  nz, sfx_wait
			ld  a, c
			add a, e
			jr  nz, sfx_pnz
			inc a
		.sfx_pnz
			ld  c, a
			djnz sfx_half
			ei
	#endasm
}

/* ====================================================================== */
/* The engine                                                              */
/* ====================================================================== */

void hud_life (void);
#include "printer.h"
#include "player.h"
#include "enemies.h"
#include "script.h"

/* the screen (rows 0-23) blank in colour t_attr */
void cls_all (void) {
	cls_area ();
	for (t_row = 22; t_row < 24; ++ t_row)
		for (t_col = 0; t_col < 32; ++ t_col) {
			#asm
					xor a
					call pr_raw
			#endasm
		}
}

/* the string sp_s typed from (t_row, t_col), a tick a letter; past column
   31 it goes on at column 0 of the next row (strings come padded to
   their lines) */
void type_text (void) {
	while (*sp_s) {
		t_tile = *sp_s ++ - 32; put_raw ();
		if (++ t_col == 32) { t_col = 0; ++ t_row; }
		sp_UpdateNow ();
		sfx_n = 7; sfx ();
		wf_n = 2; wait_frames ();
	}
}

/* the game's own files */
#include "hud.h"
#include "user.h"
#include "title.h"
#include "ending.h"

/* ====================================================================== */
/* A game                                                                  */
/* ====================================================================== */

/* the room `room` of the map: its entry, exits, flags, baddies; draws it,
   runs ENTERING ANY and ENTERING SCREEN n */
void room_enter (void) {
	gp = (unsigned char *) map_off [room];
	room_p = gp;
	room_n = room_p [R_ROOM];
	ex_l = room_p [R_EXITS];
	ex_r = room_p [R_EXITS + 1];
	ex_u = room_p [R_EXITS + 2];
	ex_d = room_p [R_EXITS + 3];
	room_fly = room_p [R_FLAGS] & RF_FLY;
	spr_hide_all ();
	sp_UpdateNow ();
	room_draw ();
	gp = room_p + R_ENEMIES;
	enemies_init ();
	enemies_colour ();
	/* where the player came in */
	o_px = px; o_py = py; o_pstate = pstate; o_pfacing = pfacing;
	o_pjt = pjt; o_pfi = pfi; o_pvx = pvx; o_ptab = ptab;
	exit_dir = 0;
	script_entering ();
}

void player_restore (void) {
	px = o_px; py = o_py; pstate = o_pstate; pfacing = o_pfacing;
	pjt = o_pjt; pfi = o_pfi; pvx = o_pvx; ptab = o_ptab;
	if (pstate == P_RISE) { pstate = P_FALL; pfi = 0; }
	pfall = 0;
}

/* the player's sprite: flickers while flicker counts */
void player_draw (void) {
	s_n = 0;
	if (flicker && (frame_ct & 2)) spr_hide ();
	else {
		s_f = pfr; s_x = px; s_y = py; spr_put ();
	}
}

/* the player is hurt (a baddie, a deadly cell), as DAMAGE_MODE says:
   1 lives: dead (ON_HIT 1: back where it came into the room) or (ON_HIT
   2) a life less and flickering where it is; 2 energy: drained */
void damage (void) {
	if (flicker) return;
	#if DAMAGE_MODE == 2
		if (life > ENERGY_DRAIN) life -= ENERGY_DRAIN; else { life = 0; over = 1; }
		hud_life ();
		if (!(frame_ct & 3)) sfx_n = 9;
	#elif ON_HIT == 2
		sfx_n = 3;
		if (-- life == 0) over = 1;
		hud_life ();
		flicker = FLICKER_FRAMES;
	#else
		dead = 1;
	#endif
}

/* a baddie touched the player (enemies_hit set hit, en_t, en_x, en_y):
   PLAYER HIT runs; unless it did OVERRIDE HIT, the damage */
void on_hit (void) {
	if (flicker) return;
	#ifdef HAS_S_HIT
		sc_override = 0;
		sc_sec = 3; script_run ();
		if (sc_override) return;
	#endif
	damage ();
}

/* lost a life (or a lot of energy) where you stand: back where you came
   into the room; 1 if it was the last */
unsigned char die (void) {
	sfx_n = 3; sfx ();
	#ifdef HAS_DEAD_FRAME
		s_n = 0; s_f = 5 + pfacing; s_x = px; s_y = py; spr_put ();
		sp_UpdateNow ();
	#endif
	for (gi = 0; gi < 8; ++ gi) {
		sp_Border (gi & 7);
		wf_n = 3; wait_frames ();
	}
	sp_Border (BORDER_COLOUR);
	#if DAMAGE_MODE == 2
		gi = ENERGY_DRAIN << 3;
		if (life > gi) life -= gi; else return 1;
	#else
		if (-- life == 0) return 1;
	#endif
	hud_life ();
	player_restore ();
	flicker = FLICKER_FRAMES;
	dead = 0;
	gp = room_p + R_ENEMIES;            /* the baddies start again too */
	enemies_init ();
	room_draw ();                       /* the toggles back as drawn */
	script_entering ();                 /* and what the script drew */
	return 0;
}

/* 1 = won, 0 = game over */
unsigned char play (void) {
	#if DAMAGE_MODE == 2
		life = ENERGY;
	#else
		life = LIVES;
	#endif
	room = START_ROOM;
	px = START_X; py = START_Y;
	pstate = P_FALL; pfi = 0; pvx = 0; pfacing = 0; pframe = 0; pkpress = 1; pfall = 0;
	pjt = 0; ptab = JUMP_TAB_DEFAULT;
	flicker = 0; won = over = 0;
	script_init ();

	t_attr = 0x07; cls_all ();
	hud_draw ();
	s_n = 0; s_c = 0x80 | PLAYER_INK; spr_colour ();
	#ifdef HAS_S_GAME
		sc_sec = 0; script_run ();
		if (sc_warp) {
			sc_warp = 0;
			room = sc_warp_n; px = sc_warp_x; py = sc_warp_y;
		}
	#endif

	while (1) {
		room_enter ();
		dead = 0;
		while (1) {
			wait_frame ();
			++ frame_ct;
			if (flicker) -- flicker;
			read_keys ();
			enemies_move ();
			#ifdef HAS_S_FRAME
				sc_sec = 4; script_run ();
			#endif
			user_frame ();
			player_move ();
			if (!exit_dir && !dead) {
				touch = hit = 0;
				player_touch ();
				enemies_hit ();
				if (hit) on_hit ();
				else if (touch) damage ();
			}
			if (k_fire_new) script_fire ();
			enemies_draw ();
			player_draw ();
			sp_UpdateNow ();
			sfx ();

			if (won) return 1;
			if (over) return 0;
			if (sc_warp) {
				sc_warp = 0;
				room = sc_warp_n; px = sc_warp_x; py = sc_warp_y;
				pstate = P_FALL; pfi = 0; pvx = 0; pfall = 0;
				break;
			}
			if (dead) {
				if (die ()) return 0;
				continue;
			}
			if (exit_dir) {
				if (exit_dir == 1) { room = ex_l; px = 240; }
				else if (exit_dir == 2) { room = ex_r; px = 0; }
				else if (exit_dir == 3) { room = ex_u; py = 160; }
				else { room = ex_d; py = 0; }
				break;
			}
		}
	}
}

/* ====================================================================== */
/* Main                                                                    */
/* ====================================================================== */

void main (void) {
	#asm
			di
	#endasm
	sp_AddMemory (0, NUMBLOCKS, 14, AD_FREE);   /* before sp_RegisterHook! */
	sp_InitIM2 (0xf1f1);
	sp_CreateGenericISR (0xf1f1);
	sp_RegisterHook (255, isr);
	gp = tiles;                                 /* (only the tiles in use) */
	for (gi = 0; gi < NTILES_USED; ++ gi) {
		sp_TileArray (tiles_idx [gi], gp);
		gp += 8;
	}
	sp_Initialize (INK_WHITE | PAPER_BLACK, 0);
	sp_Border (BORDER_COLOUR);
	for (s_n = 0; s_n < NSPR; ++ s_n) spr_create ();
	keys_init ();
	#asm
			ei
	#endasm

	while (1) {
		title ();
		if (play ()) ending_won ();
		else ending_over ();
	}
}
