/*
 * TOTETE tools - conv.c
 * The converter: config.h and gfx/ into build/assets.h and
 * build/build_cfg.h, the two headers the engine is compiled with.
 *
 *   gfx/tiles.png      256x64, 32 tiles a row, white = ink; 0-63 the font.
 *                      Only the tiles in use are stored (the font always).
 *   gfx/sprites.png    256 wide, 16x16 frames, 16 a row. Frames 0-5 are the
 *                      player facing right (stand, walk 1, walk 2, jump,
 *                      fall, dead); the baddies' figures follow, 2 frames
 *                      each, named in sprites.txt. A frame with red pixels:
 *                      red see-through, black ink, white paper; without:
 *                      black see-through, the rest ink, and a mask made for
 *                      it (the inside plus a 1 pixel halo).
 *   gfx/sprites.txt    FIRST_FRAME NAME [face]: face = mirrored copies too.
 *   gfx/rooms.txt      roomed, compact encoding, 2 header bytes (backdrop,
 *                      HDR1). Rooms named "bg ..." are backdrops.
 *   gfx/map.txt        start, the rooms of the game, their exits and
 *                      baddies (format at the top of the example's file).
 *   gfx/script.txt     the script (scc.c).
 *
 * Only what the game uses goes out: the rooms of map.txt and their
 * backdrops, the figures its baddies use, the behaviours (USE_EN_*), the
 * script's opcodes (USE_C_*, USE_A_*).
 */
#include "project.h"
#include "vendor/beeptune/song.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO_FILES_OVERRIDE
#include "vendor/stb_image.h"

/* ====================================================================== */
/* Opening a project                                                       */
/* ====================================================================== */

static void read_behaviours (Project *p) {
	char path [1100];
	Lines ls;
	int i, j, unused;
	path_join (path, p->engine, "behaviours/list.txt");
	if (!lines_read (&ls, path)) die (path, 0, "missing (the engine's list of behaviours)");
	p->nbeh = 0;
	for (i = 0; i < ls.n; i ++) {
		char *w [24];
		int n = split (ls.l [i], w, 24);
		Behaviour *b;
		if (!n) continue;
		if (!strcmp (w [0], "help") || !strcmp (w [0], "help_es")) continue;    /* the Studio's */
		if (n < 3 || num (w [1], 255) < 1) die (path, i + 1, "NAME ID sprite|tiles [harmless] [carries]");
		if (p->nbeh == MAX_BEH) die (path, i + 1, "too many behaviours");
		b = &p->beh [p->nbeh ++];
		snprintf (b->name, 32, "%s", w [0]);
		b->id = num (w [1], 255);
		b->tiles = !strcmp (w [2], "tiles");
		b->harmless = b->carries = 0;
		snprintf (b->shape, sizeof b->shape, "%s", b->tiles ? "cells" : "path");
		memset (b->label, 0, sizeof b->label);
		unused = 0;
		for (j = 3; j < n; j ++) {
			static const char *PN [] = { "X1", "Y1", "X2", "Y2", "SPEED", 0 };
			int k;
			for (k = 0; PN [k]; k ++) if (!strcmp (w [j], PN [k])) break;
			if (!PN [k]) unused = 0;
			if (!strcmp (w [j], "unused")) unused = 1;          /* unused Y2 SPEED: the Studio greys them */
			else if (PN [k] && unused) ;
			else if (strlen (w [j]) > 3 && !strcmp (w [j] + strlen (w [j]) - 3, "_es") && j + 1 < n) j ++;  /* X2_es "...": the Studio's */
			else if (!strcmp (w [j], "harmless")) b->harmless = 1;
			else if (!strcmp (w [j], "carries")) b->carries = 1;
			else if (!strcmp (w [j], "flip")) b->flip = 1;
			else if (!strcmp (w [j], "shape") && j + 1 < n) snprintf (b->shape, sizeof b->shape, "%s", w [++ j]);
			else if (PN [k] && j + 1 < n) {
				char *v = w [++ j];
				size_t l = strlen (v);
				if (v [0] == '"' && l >= 2) { v [l - 1] = 0; v ++; }
				snprintf (b->label [k], sizeof b->label [k], "%s", v);
			}
			else die (path, i + 1, "%s: harmless, carries, shape NAME, or X1..SPEED \"label\"?", w [j]);
		}
		b->used = 0;
	}
}

void project_open (Project *p, const char *dir, const char *engine) {
	char path [1100];
	memset (p, 0, sizeof (Project));
	snprintf (p->dir, 1024, "%s", dir);
	path_join (p->gfx, dir, "gfx");
	path_join (p->build, dir, "build");
	snprintf (p->engine, 1024, "%s", engine);
	path_join (path, dir, "config.h");
	config_read (&p->cfg, path);
	p->cpc = config_int (&p->cfg, "TARGET_CPC", 0) != 0;
	cfgdef_read (p);
	cfgdef_check (p);
	p->max_enemies = config_int (&p->cfg, "MAX_ENEMIES", 4);
	if (p->max_enemies < 1 || p->max_enemies > (p->cpc ? 7 : MAX_EN))
		die ("config.h", 0, "MAX_ENEMIES: 1 to %d", p->cpc ? 7 : MAX_EN);
	p->player_mode = config_int (&p->cfg, "PLAYER_MODE", 1);
	if (p->player_mode < 1 || p->player_mode > 3)
		die ("config.h", 0, "PLAYER_MODE: 1 (Phantomas), 2 (free) or 3 (short and long jumps)");
	read_behaviours (p);
}

/* ====================================================================== */
/* Images                                                                  */
/* ====================================================================== */

typedef struct {
	int w, h;
	unsigned char *px;                  /* RGBA */
} Image;

static void image_read (Image *im, const char *path) {
	int ch;
	im->px = stbi_load (path, &im->w, &im->h, &ch, 4);
	if (!im->px) die (path, 0, "can't read it as a PNG (%s)", stbi_failure_reason ());
}

static unsigned char *pixel (Image *im, int x, int y) {
	return im->px + (y * im->w + x) * 4;
}

/* ====================================================================== */
/* Tiles                                                                   */
/* ====================================================================== */

static void tiles_read (Project *p) {
	char path [1100];
	Image im;
	int t, x, y;
	path_join (path, p->gfx, "tiles.png");
	image_read (&im, path);
	if (im.w != 256 || im.h != 64) die (path, 0, "must be 256x64, it is %dx%d", im.w, im.h);
	for (t = 0; t < 256; t ++)
		for (y = 0; y < 8; y ++) {
			int b = 0;
			for (x = 0; x < 8; x ++) {
				unsigned char *c = pixel (&im, (t & 31) * 8 + x, (t >> 5) * 8 + y);
				if (c [3] >= 128 && c [0] + c [1] + c [2] >= 384) b |= 128 >> x;
			}
			p->cells [t][y] = b;
		}
	stbi_image_free (im.px);
	/* tiles 152-167: the ROM block graphics, CHR$ (128 + n) (the stories
	   editor paints with them): say so if they are something else */
	for (t = 0; t < 16; t ++)
		for (y = 0; y < 8; y ++) {
			int b = ((t & (y < 4 ? 2 : 8)) ? 0xF0 : 0) | ((t & (y < 4 ? 1 : 4)) ? 0x0F : 0);
			if (p->cells [152 + t][y] != b) {
				warn (path, 0, "tiles 152-167 are not the ROM block graphics (CHR$ 128-143); tile %d differs", 152 + t);
				return;
			}
		}
}

/* ====================================================================== */
/* gfx/tiles.txt (optional): what some tiles do, wherever they are drawn   */
/*   conveyor_left TILE...     standing on it carries you left             */
/*   conveyor_right TILE...    ... right                                   */
/*   crumble TILE [FRAME...]   gives way under your feet: shows the frames */
/*                             (up to 8), then nothing                     */
/*   anim TILE FRAME...        shows TILE, then each frame, over and over  */
/*                             (up to 8 frames)                            */
/*   push TILE                 a 2x2 block the player pushes a cell at a   */
/*                             time: TILE top left, +1 top right, +2       */
/*                             bottom left, +3 bottom right (one a game)   */
/*   keep TILE... | FIRST-LAST  in the game even if no room draws them     */
/*                             (tiles the C code draws: a title, a HUD)    */
/* A tile can be a conveyor and animated at once; crumbling, not both.     */
/* ====================================================================== */

void tprops_read (Project *p) {
	char path [1100];
	Lines ls;
	int i, j;
	memset (p->tprop, 0, sizeof p->tprop);
	memset (p->tp_crumble, 0, sizeof p->tp_crumble);
	memset (p->tp_anim, 0, sizeof p->tp_anim);
	memset (p->tile_keep, 0, sizeof p->tile_keep);
	p->push_tile = 0;
	path_join (path, p->gfx, "tiles.txt");
	if (!lines_read (&ls, path)) return;
	for (i = 0; i < ls.n; i ++) {
		char copy [1024], *w [16];
		int n, k, t;
		snprintf (copy, sizeof copy, "%s", ls.l [i]);
		n = split (copy, w, 16);
		if (!n) continue;
		if (!strcmp (w [0], "keep")) {         /* tiles C code draws: in use */
			for (j = 1; j < n; j ++) {
				int a, b;
				char *d = strchr (w [j], '-');
				if (d) { *d = 0; a = num (w [j], 255); b = num (d + 1, 255); }
				else a = b = num (w [j], 255);
				if (a < 0 || b < a) die (path, i + 1, "keep TILE or FIRST-LAST (0-255)");
				for (t = a; t <= b; t ++) p->tile_keep [t] = 1;
			}
			continue;
		}
		if (!strcmp (w [0], "push")) {         /* a 2x2 block you push: TILE..TILE+3 */
			if (n != 2) die (path, i + 1, "push TILE (the block's top left; TILE+1 top right, +2 bottom left, +3 bottom right)");
			t = num (w [1], 255);
			if (t < 1 || t > 251) die (path, i + 1, "push: tiles 1-251");
			if (p->push_tile) die (path, i + 1, "one push block a game");
			for (j = 0; j < 4; j ++) {
				if (p->tprop [t + j]) die (path, i + 1, "tile %d: a push block tile does nothing else", t + j);
				p->tprop [t + j] = TP_PUSH;
			}
			p->push_tile = t;
			continue;
		}
		if (!strcmp (w [0], "conveyor_left")) k = TP_CONV_LEFT;
		else if (!strcmp (w [0], "conveyor_right")) k = TP_CONV_RIGHT;
		else if (!strcmp (w [0], "crumble")) k = TP_CRUMBLE;
		else if (!strcmp (w [0], "anim")) k = TP_ANIM;
		else die (path, i + 1, "%s: conveyor_left, conveyor_right, crumble or anim", w [0]);
		if (n < 2) die (path, i + 1, "%s TILE...", w [0]);
		for (j = 1; j < n; j ++)
			if (num (w [j], 255) < 1 || num (w [j], 255) == 255)
				die (path, i + 1, "%s: tiles 1-254", w [j]);
		if (k == TP_CONV_LEFT || k == TP_CONV_RIGHT) {
			for (j = 1; j < n; j ++) {
				t = num (w [j], 255);
				if (p->tprop [t] & (TP_CONV_LEFT | TP_CONV_RIGHT | TP_CRUMBLE | TP_PUSH))
					die (path, i + 1, "tile %d: already a conveyor or crumbling", t);
				p->tprop [t] |= k;
			}
			continue;
		}
		t = num (w [1], 255);
		if (n - 2 > 8) die (path, i + 1, "%s: up to 8 frames", w [0]);
		if (k == TP_ANIM && n < 3) die (path, i + 1, "anim TILE FRAME...: at least one frame");
		if (p->tprop [t] & k) die (path, i + 1, "tile %d: twice", t);
		if (p->tprop [t] & TP_PUSH) die (path, i + 1, "tile %d: a push block tile does nothing else", t);
		if (k == TP_CRUMBLE && (p->tprop [t] & (TP_CONV_LEFT | TP_CONV_RIGHT | TP_ANIM)))
			die (path, i + 1, "tile %d: crumbling and a conveyor or animated", t);
		if (k == TP_ANIM && (p->tprop [t] & TP_CRUMBLE))
			die (path, i + 1, "tile %d: crumbling and animated", t);
		p->tprop [t] |= k;
		p->tp_line [t] = i + 1;
		{
			unsigned char *o = k == TP_CRUMBLE ? p->tp_crumble [t] : p->tp_anim [t];
			o [0] = n - 2;
			for (j = 2; j < n; j ++) o [j - 1] = num (w [j], 255);
		}
	}
}

static void asm_bytes (FILE *f, const unsigned char *b, int n);

/* the tiles.txt part of assets.h (after the tiles in use are known: only
   theirs go out, and their frames are then in use too):
     tp_bits     a bit a tile: it has a property
     tp_list     TILE BITS ... 0 (the cmap bits; crumbling: + its index * 64)
     tp_frames   TILE N FRAME... ... 0 (animated tiles)
     tp_crumble  N FRAME... for each crumbling tile, by index (up to 4) */
static void tprops_write (Project *p, FILE *f) {
	int t, j, any = 0, conv = 0, ncr = 0, anim = 0, idx [256], push = 0;
	unsigned char bits [32];
	Buf b = {0};
	memset (bits, 0, sizeof bits);
	if (p->push_tile && !config_int (&p->cfg, "PUSH_BLOCKS", 1))      /* turned off */
		for (j = 0; j < 4; j ++) p->tprop [p->push_tile + j] = 0;
	for (t = 1; t < 255; t ++) {
		if (!p->tprop [t] || !p->tile_used [t]) continue;
		if (p->tprop [t] & TP_PUSH) push = 1;
		any = 1;
		bits [t >> 3] |= 128 >> (t & 7);
		if (p->tprop [t] & (TP_CONV_LEFT | TP_CONV_RIGHT)) conv = 1;
		if (p->tprop [t] & TP_CRUMBLE) {
			if (ncr == 4) die ("gfx/tiles.txt", p->tp_line [t], "up to 4 crumbling tiles in use");
			idx [t] = ncr ++;
		}
		if (p->tprop [t] & TP_ANIM) anim = 1;
	}
	if (!any) return;
	fprintf (f, "#define HAS_TPROPS\n");
	if (conv) fprintf (f, "#define USE_CONVEYORS\n");
	if (ncr) fprintf (f, "#define USE_CRUMBLE\n");
	if (anim) fprintf (f, "#define USE_ANIM\n");
	if (push) fprintf (f, "#define USE_PUSH\n#define PUSH_TILE %d\n", p->push_tile);
	fprintf (f, "#asm\n\t._tp_bits\n");
	asm_bytes (f, bits, 32);
	fprintf (f, "\t._tp_list\n");
	for (t = 1; t < 255; t ++)
		if (p->tprop [t] && p->tile_used [t]) {
			buf_add (&b, t);
			if (p->tprop [t] & TP_PUSH)        /* 12 = pushable; 64 its top row, 128 its left column */
				buf_add (&b, 12 | ((t - p->push_tile) < 2 ? 64 : 0) | (((t - p->push_tile) & 1) ? 0 : 128));
			else buf_add (&b, p->tprop [t] | ((p->tprop [t] & TP_CRUMBLE) ? idx [t] << 6 : 0));
		}
	buf_add (&b, 0);
	asm_bytes (f, b.b, b.n);
	b.n = 0;
	fprintf (f, "\t._tp_frames\n");
	for (t = 1; t < 255; t ++)
		if (p->tile_used [t] && (p->tprop [t] & TP_ANIM)) {
			buf_add (&b, t);
			for (j = 0; j <= p->tp_anim [t][0]; j ++) buf_add (&b, p->tp_anim [t][j]);
		}
	buf_add (&b, 0);
	asm_bytes (f, b.b, b.n);
	b.n = 0;
	fprintf (f, "\t._tp_crumble\n");
	for (t = 1; t < 255; t ++)
		if (p->tile_used [t] && (p->tprop [t] & TP_CRUMBLE))
			for (j = 0; j <= p->tp_crumble [t][0]; j ++) buf_add (&b, p->tp_crumble [t][j]);
	buf_add (&b, 0);
	asm_bytes (f, b.b, b.n);
	fprintf (f, "#endasm\n");
	free (b.b);
}

/* ====================================================================== */
/* Room objects (shared with the script's DRAW)                            */
/*   char X Y CODE ATTR | rect X Y CODE ATTR X2 Y2 |                       */
/*   pattern X Y CODE ATTR X2 Y2 W H | zigzag X Y CODE ATTR X2 Y2          */
/* encoded as the engine's room_object () reads them:                      */
/*   char     X Y 0 CODE ATTR                                              */
/*   rect     X Y 1 CODE ATTR X2 Y2                                        */
/*   zigzag   X Y 2 CODE ATTR X2 Y2                                        */
/*   figure   X Y 0x80|(W-1)<<3|(H-1) CODE ATTR    (a pattern, one copy)   */
/*   pattern  X Y 0x40|(W-1)<<3|(H-1) CODE ATTR X2 Y2                      */
/* Returns the number of words used (the object's), 0 if w [0] is not one. */
/* ====================================================================== */

int obj_encode (Project *p, char **w, int nw, Buf *out, unsigned char *tiles,
                const char *file, int line) {
	int npar, v [8], i, k;
	if (!strcmp (w [0], "art")) return art_obj (p, w, nw, out, tiles, file, line, 22);
	if (!strcmp (w [0], "char")) { npar = 4; k = 0; }
	else if (!strcmp (w [0], "rect")) { npar = 6; k = 1; }
	else if (!strcmp (w [0], "zigzag")) { npar = 6; k = 2; }
	else if (!strcmp (w [0], "pattern")) { npar = 8; k = 3; }
	else return 0;
	if (nw < npar + 1) die (file, line, "%s needs %d numbers", w [0], npar);
	for (i = 0; i < npar; i ++) {
		v [i] = num (w [i + 1], 255);
		if (v [i] < 0) die (file, line, "%s: %s is not a number 0-255", w [0], w [i + 1]);
	}
	if (v [0] > 31 || v [1] > 23 || (k && (v [4] > 31 || v [5] > 23 || v [4] < v [0] || v [5] < v [1])))
		die (file, line, "%s: outside the screen", w [0]);
	if (k == 0) {
		buf_add (out, v [0]); buf_add (out, v [1]); buf_add (out, 0);
		buf_add (out, v [2]); buf_add (out, v [3]);
		if (v [2] != 255) tiles [v [2]] = 1;
	} else if (k == 1 || k == 2) {
		buf_add (out, v [0]); buf_add (out, v [1]); buf_add (out, k);
		buf_add (out, v [2]); buf_add (out, v [3]); buf_add (out, v [4]); buf_add (out, v [5]);
		if (v [2] != 255) tiles [v [2]] = 1;
		if (k == 2) {
			if (v [2] == 255) die (file, line, "zigzag: tile 255");
			tiles [v [2] + 1] = 1;
		}
	} else {
		int pw = v [6], ph = v [7], t;
		if (pw < 1 || pw > 8 || ph < 1 || ph > 8) die (file, line, "pattern: W and H 1 to 8");
		t = ((pw - 1) << 3) | (ph - 1);
		buf_add (out, v [0]); buf_add (out, v [1]);
		if (v [4] - v [0] + 1 == pw && v [5] - v [1] + 1 == ph) {
			buf_add (out, 0x80 | t); buf_add (out, v [2]); buf_add (out, v [3]);
		} else {
			buf_add (out, 0x40 | t); buf_add (out, v [2]); buf_add (out, v [3]);
			buf_add (out, v [4]); buf_add (out, v [5]);
		}
		if (v [2] != 255) {
			if (v [2] + pw * ph > 256) die (file, line, "pattern: tiles past 255");
			for (i = 0; i < pw * ph; i ++) tiles [v [2] + i] = 1;
		}
	}
	return npar + 1;
}

/* ====================================================================== */
/* rooms.txt                                                               */
/* ====================================================================== */

static void rooms_read (Project *p) {
	char path [1100];
	Lines ls;
	int i;
	Room *r = 0;
	int compact = 0;
	path_join (path, p->gfx, "rooms.txt");
	if (!lines_read (&ls, path)) die (path, 0, "missing");
	for (i = 0; i < ls.n; i ++) {
		char copy [1024], *w [16];
		int n;
		snprintf (copy, sizeof copy, "%s", ls.l [i]);
		n = split (copy, w, 16);
		if (!n) continue;
		if (!strcmp (w [0], "room")) {
			char *s = strstr (ls.l [i], "room") + 4;
			char *e;
			if (p->nrooms == MAX_ROOMS) die (path, i + 1, "more than %d rooms", MAX_ROOMS);
			r = &p->rooms [p->nrooms ++];
			memset (r, 0, sizeof (Room));
			while (*s == ' ' || *s == '\t') s ++;
			e = strchr (s, '#');
			if (e) *e = 0;
			e = s + strlen (s);
			while (e > s && isspace ((unsigned char) e [-1])) * -- e = 0;
			snprintf (r->name, 64, "%s", *s ? s : "room");
			r->line = i + 1;
		} else if (!strcmp (w [0], "header")) {
			if (!r) die (path, i + 1, "header outside a room");
			if (n > 1) r->hdr [0] = num (w [1], 255);
			if (n > 2) r->hdr [1] = num (w [2], 255);
			if (r->hdr [0] < 0 || r->hdr [1] < 0) die (path, i + 1, "header: numbers 0-255");
		} else if (!strcmp (w [0], "end")) {
			r = 0;
		} else if (!strcmp (w [0], "encoding")) {
			compact = (n > 1 && !strcmp (w [1], "compact"));
		} else if (!strcmp (w [0], "solid_bit")) {
			if (n < 2 || strcmp (w [1], "6")) die (path, i + 1, "the engine takes BRIGHT (bit 6) as solid: solid_bit 6");
		} else if (!strcmp (w [0], "object")) {
			die (path, i + 1, "custom objects: the engine knows none");
		} else if (r) {
			if (!obj_encode (p, w, n, &r->objs, r->tiles, path, i + 1))
				die (path, i + 1, "unknown line: %s", w [0]);
		}
	}
	if (!compact) die (path, 0, "set 'encoding compact' (the engine reads the compact encoding)");
	for (i = 0; i < p->nrooms; i ++)
		if (!strncmp (p->rooms [i].name, "bg ", 3)) p->backdrop [++ p->nbackdrops] = i;
	for (i = 0; i < p->nrooms; i ++)
		if (p->rooms [i].hdr [0] > p->nbackdrops)
			die (path, p->rooms [i].line, "room %s: backdrop %d, there are %d",
			     p->rooms [i].name, p->rooms [i].hdr [0], p->nbackdrops);
}

static int room_index (Project *p, const char *name) {
	int i;
	for (i = 0; i < p->nrooms; i ++) if (!strcmp (p->rooms [i].name, name)) return i;
	return -1;
}

/* ====================================================================== */
/* sprites.txt (figures)                                                   */
/* ====================================================================== */

static void figures_read (Project *p) {
	char path [1100];
	Lines ls;
	int i;
	path_join (path, p->gfx, "sprites.txt");
	if (!lines_read (&ls, path)) return;
	for (i = 0; i < ls.n; i ++) {
		char *w [8];
		int n = split (ls.l [i], w, 8);
		Figure *f;
		if (!n) continue;
		if (n < 2 || num (w [0], 255) < 6) die (path, i + 1, "FIRST_FRAME NAME [face] (frames 0-5 are the player)");
		if (p->nfig == MAX_FIG) die (path, i + 1, "too many figures");
		f = &p->fig [p->nfig ++];
		f->first = num (w [0], 255);
		snprintf (f->name, 64, "%s", w [1]);
		f->face = (n > 2 && !strcmp (w [2], "face"));
	}
}

static int figure_index (Project *p, const char *name) {
	int i;
	for (i = 0; i < p->nfig; i ++) if (!strcmp (p->fig [i].name, name)) return i;
	return -1;
}

/* ====================================================================== */
/* map.txt                                                                 */
/* ====================================================================== */

static void map_read (Project *p) {
	char path [1100];
	Lines ls;
	int i, j, k;
	MapRoom *m = 0;
	path_join (path, p->gfx, "map.txt");
	if (!lines_read (&ls, path)) die (path, 0, "missing");
	for (i = 0; i < ls.n; i ++) {
		char *w [16];
		int n = split (ls.l [i], w, 16);
		if (!n) continue;
		if (!strcmp (w [0], "start")) {
			if (n != 4) die (path, i + 1, "start ROOM X Y");
			snprintf (p->start, 64, "%s", w [1]);
			p->start_x = num (w [2], 240);
			p->start_y = num (w [3], 160);
			if (p->start_x < 0 || p->start_y < 0) die (path, i + 1, "start: x 0-240, y 0-160");
		} else if (!strcmp (w [0], "room")) {
			int a = 1;
			if (p->nmap == MAX_MAP) die (path, i + 1, "more than %d rooms", MAX_MAP);
			if (n > 1 && isdigit ((unsigned char) w [1][0])) {
				if (num (w [1], 255) != p->nmap)
					die (path, i + 1, "room %s: numbered %s, but it is room %d (they count from 0 in order)",
					     n > 2 ? w [2] : "", w [1], p->nmap);
				a = 2;
			}
			if (n < a + 5) die (path, i + 1, "room [N] NAME LEFT RIGHT UP DOWN [fly] [uses DESIGN] [at X Y]");
			m = &p->map [p->nmap ++];
			memset (m, 0, sizeof (MapRoom));
			snprintf (m->name, 64, "%s", w [a]);
			snprintf (m->design, 64, "%s", w [a]);
			for (j = 0; j < p->nmap - 1; j ++)
				if (!strcmp (p->map [j].name, m->name)) die (path, i + 1, "room %s twice in the map (to draw it again: room OTHER_NAME ... uses %s)", m->name, m->name);
			for (j = 0; j < 4; j ++) snprintf (m->exn [j], 64, "%s", w [a + 1 + j]);
			for (j = a + 5; j < n; j ++) {
				if (!strcmp (w [j], "fly")) m->flags |= 1;
				else if (!strcmp (w [j], "uses") && j + 1 < n) snprintf (m->design, 64, "%s", w [++ j]);
				else if (!strcmp (w [j], "at") && j + 2 < n) {
					m->gx = atoi (w [j + 1]); m->gy = atoi (w [j + 2]); m->has_pos = 1;
					j += 2;
				}
				else die (path, i + 1, "%s: fly, uses DESIGN or at X Y", w [j]);
			}
			m->room = room_index (p, m->design);
			if (m->room < 0) die (path, i + 1, "room %s is not in rooms.txt", m->design);
			m->line = i + 1;
		} else {
			Enemy *e;
			int b = -1;
			for (j = 0; j < p->nbeh; j ++) if (!strcmp (p->beh [j].name, w [0])) b = j;
			if (b < 0) die (path, i + 1, "unknown line (or behaviour): %s", w [0]);
			if (!m) die (path, i + 1, "a baddie before the first room");
			if (m->nen == p->max_enemies) die (path, i + 1, "more than MAX_ENEMIES (%d) baddies in a room", p->max_enemies);
			if (n != 8) die (path, i + 1, "%s X1 Y1 X2 Y2 SPEED %s", w [0], p->beh [b].tiles ? "TILE ATTR" : "FIGURE INK");
			e = &m->en [m->nen ++];
			e->beh = b;
			e->line = i + 1;
			for (k = 0; k < 5; k ++) {
				e->v [k] = num (w [k + 1], 255);
				if (e->v [k] < 0) die (path, i + 1, "%s is not a number 0-255", w [k + 1]);
			}
			if (p->beh [b].tiles) {
				e->frame = num (w [6], 255);
				e->mode = num (w [7], 255);
				if (e->frame < 0 || e->mode < 0) die (path, i + 1, "TILE and ATTR: 0-255");
			} else {
				snprintf (e->fig, 64, "%s", w [6]);
				if (figure_index (p, w [6]) < 0) die (path, i + 1, "figure %s is not in sprites.txt", w [6]);
				e->mode = num (w [7], 127);
				if (e->mode < 0) die (path, i + 1, "INK: 0-7, +64 BRIGHT");
			}
			p->beh [b].used = 1;
		}
	}
	if (!p->nmap) die (path, 0, "no rooms");
	p->start_room = -1;
	for (i = 0; i < p->nmap; i ++) {
		if (!strcmp (p->map [i].name, p->start)) p->start_room = i;
		for (j = 0; j < 4; j ++) {
			if (!strcmp (p->map [i].exn [j], "-")) { p->map [i].ex [j] = 255; continue; }
			p->map [i].ex [j] = -1;
			for (k = 0; k < p->nmap; k ++) if (!strcmp (p->map [k].name, p->map [i].exn [j])) p->map [i].ex [j] = k;
			if (p->map [i].ex [j] < 0)
				die (path, p->map [i].line, "exit to %s, not a room of map.txt", p->map [i].exn [j]);
		}
	}
	if (p->start_room < 0) die (path, 0, "needs \"start ROOM X Y\" with one of its rooms");
}

/* ====================================================================== */
/* Sprites                                                                 */
/* ====================================================================== */

typedef struct {
	unsigned char ink [16][16], mask [16][16];   /* mask 1 = see-through */
	int empty;
} Pic;

static void auto_mask (Pic *pc) {
	unsigned char out [16][16];
	int st [600][2], sp = 0, x, y, dx, dy;
	memset (out, 0, sizeof out);
	for (x = 0; x < 16; x ++) {
		st [sp][0] = x; st [sp ++][1] = 0;
		st [sp][0] = x; st [sp ++][1] = 15;
		st [sp][0] = 0; st [sp ++][1] = x;
		st [sp][0] = 15; st [sp ++][1] = x;
	}
	while (sp) {
		sp --;
		x = st [sp][0]; y = st [sp][1];
		if (x < 0 || x > 15 || y < 0 || y > 15 || out [y][x] || pc->ink [y][x]) continue;
		out [y][x] = 1;
		if (sp < 590) {
			st [sp][0] = x + 1; st [sp ++][1] = y;
			st [sp][0] = x - 1; st [sp ++][1] = y;
			st [sp][0] = x; st [sp ++][1] = y + 1;
			st [sp][0] = x; st [sp ++][1] = y - 1;
		}
	}
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 16; x ++) {
			int keep = out [y][x];
			for (dy = -1; dy <= 1; dy ++)
				for (dx = -1; dx <= 1; dx ++)
					if (x + dx >= 0 && x + dx < 16 && y + dy >= 0 && y + dy < 16 && pc->ink [y + dy][x + dx]) keep = 0;
			pc->mask [y][x] = keep;
		}
}

static void pic_read (Image *im, int n, Pic *pc) {
	int ox = (n & 15) * 16, oy = (n >> 4) * 16, x, y, red = 0;
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 16; x ++) {
			unsigned char *c = pixel (im, ox + x, oy + y);
			if (c [3] >= 128 && c [0] > 160 && c [1] < 100 && c [2] < 100) red = 1;
		}
	pc->empty = 1;
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 16; x ++) {
			unsigned char *c = pixel (im, ox + x, oy + y);
			int a = c [3] >= 128, dark = c [0] + c [1] + c [2] < 384;
			int isred = a && c [0] > 160 && c [1] < 100 && c [2] < 100;
			if (red) {
				pc->ink [y][x] = a && !isred && dark;
				pc->mask [y][x] = !a || isred;
			} else {
				pc->ink [y][x] = a && !dark;
				pc->mask [y][x] = 0;
			}
			if (pc->ink [y][x] || !pc->mask [y][x]) pc->empty = 0;
		}
	if (!red) {
		auto_mask (pc);
		pc->empty = 1;
		for (y = 0; y < 16; y ++) for (x = 0; x < 16; x ++) if (pc->ink [y][x]) pc->empty = 0;
	}
}

static void pic_mirror (Pic *a, Pic *b) {
	int x, y;
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 16; x ++) {
			b->ink [y][x] = a->ink [y][15 - x];
			b->mask [y][x] = a->mask [y][15 - x];
		}
	b->empty = a->empty;
}

/* splib2 masked data: per column 16 lines then 8 blank, (graphic, mask) */
static void pic_bytes (Pic *pc, unsigned char *o) {
	int half, y, x, n = 0;
	for (half = 0; half < 16; half += 8) {
		for (y = 0; y < 16; y ++) {
			int g = 0, m = 0;
			for (x = 0; x < 8; x ++) {
				if (pc->ink [y][half + x]) g |= 128 >> x;
				if (pc->mask [y][half + x]) m |= 128 >> x;
			}
			o [n ++] = g; o [n ++] = m;
		}
		for (y = 0; y < 8; y ++) { o [n ++] = 0; o [n ++] = 255; }
	}
}

/* the frames that go out, each stored once */
static unsigned char fdata [MAX_FRAMES][96];
static int nfdata;
static int ftab [MAX_FRAMES], nftab;

static void frame_out (Pic *pc) {
	unsigned char b [96];
	int i;
	if (nftab == MAX_FRAMES) die ("sprites.png", 0, "too many frames");
	pic_bytes (pc, b);
	for (i = 0; i < nfdata; i ++) if (!memcmp (fdata [i], b, 96)) break;
	if (i == nfdata) memcpy (fdata [nfdata ++], b, 96);
	ftab [nftab ++] = i;
}

static int has_dead;

static void sprites_conv (Project *p) {
	char path [1100];
	Image im;
	Pic pc, mr;
	int i, nf;
	path_join (path, p->gfx, "sprites.png");
	image_read (&im, path);
	if (im.w != 256 || im.h % 16) die (path, 0, "must be 256 wide, rows of 16x16 frames");
	nf = (im.h / 16) * 16;
	nfdata = nftab = 0;
	/* the player: 0-5 right, then 0-5 left */
	for (i = 0; i < 6; i ++) { pic_read (&im, i, &pc); frame_out (&pc); if (i == 5) has_dead = !pc.empty; }
	for (i = 0; i < 6; i ++) { pic_read (&im, i, &pc); pic_mirror (&pc, &mr); frame_out (&mr); }
	/* the figures the baddies use */
	for (i = 0; i < p->nmap; i ++) {
		int j;
		for (j = 0; j < p->map [i].nen; j ++)
			if (!p->beh [p->map [i].en [j].beh].tiles)
				p->fig [figure_index (p, p->map [i].en [j].fig)].used = 1;
	}
	for (i = 0; i < p->nfig; i ++) {
		Figure *f = &p->fig [i];
		int k;
		if (!f->used) continue;
		if (f->first + 2 > nf) die (path, 0, "figure %s: frames %d-%d, the sheet has %d", f->name, f->first, f->first + 1, nf);
		f->out = nftab;
		for (k = 0; k < 2; k ++) { pic_read (&im, f->first + k, &pc); frame_out (&pc); }
		if (f->face)
			for (k = 0; k < 2; k ++) { pic_read (&im, f->first + k, &pc); pic_mirror (&pc, &mr); frame_out (&mr); }
	}
	stbi_image_free (im.px);
}

/* ====================================================================== */
/* Output                                                                  */
/* ====================================================================== */

static void asm_bytes (FILE *f, const unsigned char *b, int n) {
	int i;
	for (i = 0; i < n; i ++) {
		if (i % 16 == 0) fprintf (f, "%s\t\tdefb ", i ? "\n" : "");
		else fputc (',', f);
		fprintf (f, "%d", b [i]);
	}
	if (n) fputc ('\n', f);
}

static void up (char *o, const char *s) {
	for (; *s; s ++) *o ++ = isalnum ((unsigned char) *s) ? toupper ((unsigned char) *s) : '_';
	*o = 0;
}

/* mode 2: the jump, a table of (down, across) pairs ending in 128, made
   from JUMP_HEIGHT and JUMP_LENGTH: up and back to the same height */
static void jump_free (Project *p, Buf *o) {
	int h = config_int (&p->cfg, "JUMP_HEIGHT", 34);
	int l = config_int (&p->cfg, "JUMP_LENGTH", 48);
	int rise = config_int (&p->cfg, "JUMP_RISE", 0);
	int v = 1, sum = 0, n, i, acc = 0, done = 0, up [64], k = 0;
	if (rise > 0) {                         /* straight up at RISE pixels a frame, */
		n = (h + rise - 1) / rise;          /* then the fall: the old way */
		for (i = 0; i < n; i ++) {
			int dy = i == n - 1 ? h - rise * (n - 1) : rise;
			acc += l;
			buf_add (o, (- dy) & 255);
			buf_add (o, acc / n - done);
			done = acc / n;
		}
		buf_add (o, 128);
		return;
	}
	while (sum + v <= h) { sum += v; v ++; }
	/* speeds 1..v-1 add to sum; the rest of h goes in the first frame */
	for (i = v - 1; i >= 1; i --) up [k ++] = i;
	if (k == 0) up [k ++] = 1;
	up [0] += h - sum;
	n = k * 2;
	for (i = 0; i < n; i ++) {
		int dy = i < k ? - up [i] : up [n - 1 - i];
		int dx;
		acc += l;
		dx = acc / n - done;
		done += dx;
		buf_add (o, dy & 255);
		buf_add (o, dx);
	}
	buf_add (o, 128);
}

/* mode 3: short and long jumps, one table: JUMP_LONG frames up at
   JUMP_SPEED, then slowing a pixel a frame to the top (the fall goes on
   from there); the short jump starts at JUMP_LONG - JUMP_SHORT, or skips
   from JUMP_SHORT to JUMP_LONG (player.h). Across: steered, 0 here */
static void jump_two (Project *p, Buf *o) {
	int v = config_int (&p->cfg, "JUMP_SPEED", 4);
	int ns = config_int (&p->cfg, "JUMP_SHORT", 3);
	int nl = config_int (&p->cfg, "JUMP_LONG", 7);
	int i;
	if (v < 1 || v > 8) die ("config.h", 0, "JUMP_SPEED: 1 to 8");
	if (ns < 1 || nl <= ns || nl > 40) die ("config.h", 0, "JUMP_SHORT, JUMP_LONG: 1 or more, and the long one longer (40 at most)");
	for (i = 0; i < nl; i ++) { buf_add (o, (- v) & 255); buf_add (o, 0); }
	for (i = v - 1; i >= 1; i --) { buf_add (o, (- i) & 255); buf_add (o, 0); }
	buf_add (o, 128);
}

/* sound/title.txt or sound/title.bts: the title song (Beeptune) */
static void song_read (Project *p) {
	static Song song;
	static unsigned char b [65536];
	char path [1100], msg [256];
	size_t n;
	FILE *f;
	p->song.n = 0;
	path_join (path, p->dir, "sound/title.txt");
	f = fopen (path, "rb");
	if (!f) {
		path_join (path, p->dir, "sound/title.bts");
		f = fopen (path, "rb");
	}
	if (!f) return;
	fclose (f);
	if (song_load (&song, path, msg, sizeof msg)) die (path, 0, "%s", msg);
	n = song_encode (&song, b, sizeof b);
	if (!n) die (path, 0, "the song doesn't fit");
	buf_addn (&p->song, b, (int) n);
}

void conv_run (Project *p) {
	char path [1100];
	FILE *f;
	Buf rooms = {0}, maps = {0}, jt = {0};
	int roff [MAX_ROOMS], moff [MAX_MAP], nout = 0, i, j, t, ntused = 0;
	int nspr, nblocks, adfree;
	int packed = 0, nrdict = 0, rbuf = 0;
	unsigned char rdict [256];

	if (p->cpc) { cpc_palette_read (p); cpc_tiles_read (p); }
	else tiles_read (p);
	tprops_read (p);
	art_reset (p);
	art_prescan (p);
	rooms_read (p);
	figures_read (p);
	map_read (p);
	sfx_read (p);
	if (p->cpc) cpc_songs (p);
	else song_read (p);
	stories_compile (p);
	script_compile (p);
	if (p->cpc) cpc_sprites_conv (p, figure_index);
	else sprites_conv (p);

	/* the rooms that go out: those of the map and their backdrops */
	for (i = 0; i < p->nmap; i ++) {
		Room *r = &p->rooms [p->map [i].room];
		r->used = 1;
		if (r->hdr [0]) p->rooms [p->backdrop [r->hdr [0]]].used = 1;
	}
	for (i = 0; i < p->nrooms; i ++) {
		Room *r = &p->rooms [i];
		if (!r->used) continue;
		r->out = nout ++;
		for (t = 0; t < 256; t ++) if (r->tiles [t]) p->tile_used [t] = 1;
	}
	for (i = 0; i < p->nrooms; i ++) {
		Room *r = &p->rooms [i];
		if (!r->used) continue;
		roff [r->out] = rooms.n;
		buf_add (&rooms, r->hdr [0] ? p->rooms [p->backdrop [r->hdr [0]]].out + 1 : 0);
		buf_add (&rooms, r->hdr [1]);
		buf_addn (&rooms, r->objs.b, r->objs.n);
		buf_add (&rooms, 255);
	}
	for (t = 0; t < 64; t ++) p->tile_used [t] = 1;
	if (config_int (&p->cfg, "COMPRESS_ROOMS", 0))
		packed = rooms_compress (&rooms, roff, nout, rdict, &nrdict, &rbuf);

	/* the map: per room its rooms_data index, exits, flags, baddies */
	for (i = 0; i < p->nmap; i ++) {
		MapRoom *m = &p->map [i];
		moff [i] = maps.n;
		buf_add (&maps, p->rooms [m->room].out);
		for (j = 0; j < 4; j ++) buf_add (&maps, m->ex [j]);
		buf_add (&maps, m->flags);
		buf_add (&maps, m->nen);
		for (j = 0; j < m->nen; j ++) {
			Enemy *e = &m->en [j];
			Behaviour *b = &p->beh [e->beh];
			int k, fr, mode;
			if (b->tiles) {
				fr = e->frame; mode = e->mode;
				if (fr != 255) p->tile_used [fr] = 1;
			} else {
				Figure *fg = &p->fig [figure_index (p, e->fig)];
				fr = fg->out;
				mode = (e->mode & 0x47) | (fg->face ? 0x10 : 0);
			}
			{               /* a box / span drawn up or left: the engine
			                   gets it in order, and (sprites) starts at
			                   that corner: MODE +32 at X2, +128 at Y2 */
				int v [5], box = !strcmp (b->shape, "box");
				memcpy (v, e->v, sizeof v);
				if (b->flip && v [2] < v [0]) {         /* (list.txt: flip) */
					int x = v [0]; v [0] = v [2]; v [2] = x;
					mode |= 0x20; p->en_flip = 1;
				}
				if (b->flip && box && v [3] < v [1]) {
					int y = v [1]; v [1] = v [3]; v [3] = y;
					mode |= 0x80; p->en_flip = 1;
				}
				buf_add (&maps, b->id);
				for (k = 0; k < 5; k ++) buf_add (&maps, v [k]);
			}
			buf_add (&maps, fr);
			buf_add (&maps, mode);
		}
	}
	for (t = 0; t < 256; t ++) if (p->tile_keep [t]) p->tile_used [t] = 1;
	if ((config_int (&p->cfg, "ITEMS", 0) > 0 && config_int (&p->cfg, "ITEMS_X", 0) != 255) || p->use_a [0x32]) {
		int c0 = config_int (&p->cfg, "ITEM_CHAR", 192);     /* the items' tiles: 4 each */
		for (t = c0; t < c0 + 4 * p->item_max && t < 256; t ++) p->tile_used [t] = 1;
		if (c0 + 4 * p->item_max > 256) die ("config.h", 0, "ITEM_CHAR + 4 x items (%d) goes past tile 255", p->item_max);
	}
	if (p->push_tile)                       /* one tile of the block in use: all four */
		for (t = 0; t < 4; t ++) if (p->tile_used [p->push_tile + t])
			for (j = 0; j < 4; j ++) p->tile_used [p->push_tile + j] = 1;
	for (t = 1; t < 255; t ++)              /* tiles.txt frames of tiles in use */
		if (p->tile_used [t] && (p->tprop [t] & (TP_CRUMBLE | TP_ANIM))) {
			unsigned char *o = (p->tprop [t] & TP_CRUMBLE) ? p->tp_crumble [t] : p->tp_anim [t];
			for (j = 1; j <= o [0]; j ++) p->tile_used [o [j]] = 1;
		}
	for (t = 0; t < 256; t ++) if (p->tile_used [t]) ntused ++;
	if (p->player_mode == 2) jump_free (p, &jt);
	if (p->player_mode == 3) jump_two (p, &jt);

	/* build_cfg.h: memory for splib2's sprites (ZX), the machine (CPC) */
	nspr = 1 + p->max_enemies;
	nblocks = nspr * 10 + 9;
	adfree = 0xF000 - nblocks * 15;
	path_join (path, p->build, "build_cfg.h");
	f = fopen (path, "w");
	if (!f) die (path, 0, "can't write it (is there a build/ folder?)");
	fprintf (f, "/* Made by totete from config.h. Do not edit. */\n");
	if (p->cpc) {
		fprintf (f, "#define TARGET_CPC 1\n#define NSPR %d\n", nspr);
		fprintf (f, "#define WYZ_SONG_BUFFER %d\n", 0x9000 - p->mus_max);
	} else {
		fprintf (f, "#pragma output STACKPTR=%d\n", adfree);
		fprintf (f, "#define NSPR %d\n#define NUMBLOCKS %d\n#define AD_FREE %d\n", nspr, nblocks, adfree);
	}
	fclose (f);
	cfgdef_write (p);

	/* assets.h */
	path_join (path, p->build, "assets.h");
	f = fopen (path, "w");
	if (!f) die (path, 0, "can't write it");
	fprintf (f, "/* Made by totete from gfx/. Do not edit: build again. */\n\n");
	fprintf (f, "#define NTILES_USED %d\n", ntused);
	fprintf (f, "#define NROOMS %d\n", p->nmap);
	fprintf (f, "#define START_ROOM %d\n#define START_X %d\n#define START_Y %d\n",
	         p->start_room, p->start_x, p->start_y);
	fprintf (f, "#define PF_LEFT 6\n");
	if (p->cpc ? cpc_has_dead () : has_dead) fprintf (f, "#define HAS_DEAD_FRAME\n");
	if (packed) fprintf (f, "#define ROOMS_PACKED\n#define ROOM_BUF %d\n", rbuf);
	if (p->art_used) fprintf (f, "#define USE_ART\n");
	if (p->nshared) fprintf (f, "#define ART_SHARED\nextern unsigned int art_off [];\n");
	sfx_write (p, f, 0);
	if (p->cpc) {
		static const char *kn [5] = { "KEY_LEFT", "KEY_RIGHT", "KEY_JUMP", "KEY_JUMP2", "KEY_FIRE" };
		static const char *kd [5] = { "'o'", "'p'", "'q'", "'a'", "' '" };
		int k;
		if (p->song.n) fprintf (f, "#define HAS_TITLE_SONG\n");
		fprintf (f, "extern unsigned char sfx_prio [];\nextern unsigned char cpc_inks [];\nextern unsigned char spr_empty [];\n");
		/* the keys: (0x40 | line) << 8 | bit */
		for (k = 0; k < 5; k ++) {
			const char *v = config_str (&p->cfg, kn [k], kd [k]);
			int c = (v [0] == '\'' && v [1]) ? (unsigned char) v [1] : 0, kc = c ? cpc_key (c) : 0;
			if (c && !kc) die ("config.h", 0, "%s: %s is not a key the CPC has", kn [k], v);
			fprintf (f, "#define KC_%s 0x%04X\n", kn [k] + 4, kc);
		}
	} else {
		if (p->song.n) fprintf (f, "#define HAS_TITLE_SONG\nextern unsigned char title_song [];\n");
		fprintf (f, "extern unsigned char sfx_table [];\n");
	}
	for (i = 0; i < p->nbeh; i ++) {
		char u [40];
		up (u, p->beh [i].name);
		fprintf (f, "#define E_%s %d\n", u, p->beh [i].id);
		if (p->beh [i].used) fprintf (f, "#define USE_EN_%s\n", u);
	}
	for (i = 0; i < p->nfig; i ++) {
		char u [70];
		if (!p->fig [i].used) continue;
		up (u, p->fig [i].name);
		fprintf (f, "#define F_%s %d\n", u, p->fig [i].out);
	}
	if (p->has_script) {
		static const char *kinds [] = { "GAME", "ANY", "FIRE", "HIT", "FRAME", "SCREEN", "FIRE_N", "SUB" };
		fprintf (f, "#define USE_SCRIPT\n");
		for (i = 0; i < 8; i ++) if (p->has_s [i]) fprintf (f, "#define HAS_S_%s\n", kinds [i]);
		for (i = 0; i < 256; i ++) {
			if (p->use_c [i]) fprintf (f, "#define USE_C_%02X\n", i);
			if (p->use_a [i]) fprintf (f, "#define USE_A_%02X\n", i);
		}
		if (p->en_write) fprintf (f, "#define SC_EN_WRITE\n");
		if (p->en_i) fprintf (f, "#define SC_EN_I\n");
	}
	if (p->en_flip) fprintf (f, "#define EN_FLIP\n");
	fprintf (f, "\nextern unsigned char tiles [];\nextern unsigned char tiles_idx [];\n");
	fprintf (f, "extern unsigned char tp_bits [];\nextern unsigned char tp_list [];\nextern unsigned char tp_frames [];\nextern unsigned char tp_crumble [];\n");
	fprintf (f, "extern unsigned char sprite_frames [];\nextern unsigned int sprite_ftab [];\n");
	fprintf (f, "extern unsigned char rooms_data [];\nextern unsigned int rooms_off [];\n");
	fprintf (f, "extern unsigned int map_off [];\n");
	if (p->player_mode >= 2) fprintf (f, "extern unsigned char jump_free [];\n");
	if (p->has_script)
		fprintf (f, "extern unsigned char script_index [];\nextern unsigned char script_data [];\nextern unsigned char script_texts [];\n");
	fprintf (f, "\n#asm\n\t._tiles\n");
	{
		Buf tb = {0}, ti = {0};
		for (t = 0; t < 256; t ++)
			if (p->tile_used [t]) {
				if (p->cpc) buf_addn (&tb, p->pat [t], 16);
				else buf_addn (&tb, p->cells [t], 8);
				buf_add (&ti, t);
			}
		asm_bytes (f, tb.b, tb.n);
		fprintf (f, "\t._tiles_idx\n");
		asm_bytes (f, ti.b, ti.n);
	}
	fprintf (f, "#endasm\n");
	tprops_write (p, f);
	fprintf (f, "#asm\n");
	if (p->cpc) {
		unsigned char hw [16];
		cpc_frames_write (f);
		for (i = 0; i < 16; i ++) hw [i] = cpc_hw_ink (p->pal [i]);
		fprintf (f, "\t._cpc_inks\n");
		asm_bytes (f, hw, 16);
	} else {
		fprintf (f, "\t._sprite_frames\n");
		{
			unsigned char blank [16];
			for (i = 0; i < 16; i += 2) { blank [i] = 0; blank [i + 1] = 255; }
			asm_bytes (f, blank, 16);
			fprintf (f, "\t.sf_data\n");
			for (i = 0; i < nfdata; i ++) asm_bytes (f, fdata [i], 96);
		}
		fprintf (f, "\t._sprite_ftab\n");
		for (i = 0; i < nftab; i ++) fprintf (f, "\t\tdefw sf_data + %d\n", ftab [i] * 96);
	}
	fprintf (f, "\t._rooms_off\n");
	for (i = 0; i < nout; i ++) fprintf (f, "\t\tdefw %d\n", roff [i]);
	if (packed) {
		fprintf (f, "\t.room_dict\t\t\t\t; the dictionary, right before the buffer\n");
		if (nrdict) asm_bytes (f, rdict, nrdict);
		fprintf (f, "\t._room_buf\n\t\tdefs %d\n", rbuf);
	}
	fprintf (f, "\t._rooms_data\n");
	asm_bytes (f, rooms.b, rooms.n);
	art_write (p, f);
	fprintf (f, "\t._map_off\n");
	for (i = 0; i < p->nmap; i ++) fprintf (f, "\t\tdefw map_data + %d\n", moff [i]);
	fprintf (f, "\t.map_data\n");
	asm_bytes (f, maps.b, maps.n);
	if (p->player_mode >= 2) {
		fprintf (f, "\t._jump_free\n");
		asm_bytes (f, jt.b, jt.n);
	}
	if (p->has_script) {
		fprintf (f, "\t._script_index\n");
		asm_bytes (f, p->sc_index.b, p->sc_index.n);
		fprintf (f, "\t._script_data\n");
		asm_bytes (f, p->sc_data.b, p->sc_data.n);
		fprintf (f, "\t._script_texts\n");
		if (p->sc_texts.n) asm_bytes (f, p->sc_texts.b, p->sc_texts.n);
		else fprintf (f, "\t\tdefb 0\n");
	}
	if (p->cpc) {
		cpc_sfx_write (p, f);
		fprintf (f, "\t._wyz_songs\n\t\tdefw wyz_song_title, wyz_song_empty\n");
		fprintf (f, "\t.wyz_song_title\n");
		if (p->song.n) asm_bytes (f, p->song.b, p->song.n);
		fprintf (f, "\t.wyz_song_empty\n");
		asm_bytes (f, p->song_empty.b, p->song_empty.n);
		fwrite (p->song_ins.b, 1, p->song_ins.n, f);
	} else {
		sfx_write (p, f, 1);
		if (p->song.n) {
			fprintf (f, "\t._title_song\n");
			asm_bytes (f, p->song.b, p->song.n);
		}
	}
	fprintf (f, "#endasm\n");
	fclose (f);

	/* behaviours.h: the code of the behaviours in use, and their tables */
	path_join (path, p->build, "behaviours.h");
	f = fopen (path, "w");
	if (!f) die (path, 0, "can't write it");
	{
		int maxid = 0, carry = 0;
		fprintf (f, "/* Made by totete from the map's baddies. Do not edit. */\n\n");
		for (i = 0; i < p->nbeh; i ++) {
			if (p->beh [i].id > maxid) maxid = p->beh [i].id;
			if (p->beh [i].used) {
				fprintf (f, "#include \"behaviours/%s.h\"\n", p->beh [i].name);
				if (p->beh [i].carries) carry = 1;
			}
		}
		fprintf (f, "\n#asm\n\t.ei_jump\n");
		for (t = 0; t <= maxid; t ++) {
			for (i = 0; i < p->nbeh; i ++) if (p->beh [i].id == t && p->beh [i].used) break;
			fprintf (f, "\t\tdefw %s%s\n", i < p->nbeh ? "ei_" : "ei_ret", i < p->nbeh ? p->beh [i].name : "");
		}
		fprintf (f, "\t.em_jump\n");
		for (t = 0; t <= maxid; t ++) {
			for (i = 0; i < p->nbeh; i ++) if (p->beh [i].id == t && p->beh [i].used) break;
			fprintf (f, "\t\tdefw %s%s\n", i < p->nbeh ? "em_" : "em_ret", i < p->nbeh ? p->beh [i].name : "");
		}
		fprintf (f, "\t.en_kind\t\t\t\t; 1 a sprite, 2 it hurts, 4 it carries\n\t\tdefb 0");
		for (t = 1; t <= maxid; t ++) {
			int k = 0;
			for (i = 0; i < p->nbeh; i ++) if (p->beh [i].id == t) {
				Behaviour *b = &p->beh [i];
				k = (b->tiles ? 0 : 1) | (b->harmless || b->tiles ? 0 : 2) | (b->carries ? 4 : 0);
			}
			fprintf (f, ", %d", k);
		}
		fprintf (f, "\n#endasm\n");
		if (carry) fprintf (f, "#define USE_CARRY\n");
	}
	fclose (f);

	info ("totete: %d tiles, %d frames (%d stored), %d rooms (%d bytes), map %d bytes, script %d bytes, %d sound effects%s",
	        ntused, p->cpc ? cpc_nframes () : nftab, p->cpc ? cpc_nframes () : nfdata, nout, rooms.n, maps.n,
	        p->sc_data.n + p->sc_index.n + p->sc_texts.n, p->nsfx, p->song.n ? ", a title song" : "");
}
