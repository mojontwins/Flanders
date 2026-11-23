/*
 * TOTETE tools - cpc.c
 * What an Amstrad CPC game (config.h: #define TARGET_CPC 1) needs from its
 * folder, and its outputs:
 *
 *   gfx/palette.txt   the 16 pens: firmware colours 0-26 (pen 0 is the
 *                     sprites' see-through colour, any colour on screen)
 *   gfx/tiles.png     128x64: 256 tiles of 4x8 mode 0 pixels, 32 a row
 *   gfx/sprites.png   128 wide: 8x16 frames, 16 a row; transparent pixels
 *                     are pen 0, see-through (the others: pens 1-15)
 *   sound/sfx.txt     the effects, for the WYZ player (see cpc_sfx_*)
 *   sound/title.wyz   the title song (WYZ Tracker 2.0), optional
 *
 *   build/game.sna    a snapshot, build/game.cdt a tape (RUN")
 *
 * A pixel's pen: the palette colour it is (exactly, or the nearest).
 */
#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "vendor/stb_image.h"
#include "vendor/zx0/zx0.h"

#define MAX_OFFSET_ZX0  32640

/* the 27 colours (firmware numbers), their RGB and hardware inks */
const unsigned char cpc_rgb [27][3] = {
	{0,0,0}, {0,0,128}, {0,0,255}, {128,0,0}, {128,0,128}, {128,0,255}, {255,0,0},
	{255,0,128}, {255,0,255}, {0,128,0}, {0,128,128}, {0,128,255}, {128,128,0},
	{128,128,128}, {128,128,255}, {255,128,0}, {255,128,128}, {255,128,255},
	{0,255,0}, {0,255,128}, {0,255,255}, {128,255,0}, {128,255,128}, {128,255,255},
	{255,255,0}, {255,255,128}, {255,255,255}
};
static const unsigned char cpc_hw [27] = {
	0x14, 0x04, 0x15, 0x1C, 0x18, 0x1D, 0x0C, 0x05, 0x0D, 0x16, 0x06, 0x17, 0x1E, 0x00,
	0x1F, 0x0E, 0x07, 0x0F, 0x12, 0x02, 0x13, 0x1A, 0x19, 0x1B, 0x0A, 0x03, 0x0B
};
/* a palette for games without palette.txt */
const unsigned char cpc_default_pal [16] = { 0, 26, 6, 24, 18, 2, 15, 13, 3, 9, 1, 12, 20, 8, 16, 11 };

/* ====================================================================== */
/* The palette and pens                                                    */
/* ====================================================================== */

void cpc_palette_read (Project *p) {
	char path [1100];
	Lines ls;
	int i, k = 0;
	memcpy (p->pal, cpc_default_pal, 16);
	path_join (path, p->gfx, "palette.txt");
	if (!lines_read (&ls, path)) return;
	for (i = 0; i < ls.n; i ++) {
		char *w [20];
		int n = split (ls.l [i], w, 20), j;
		for (j = 0; j < n; j ++) {
			int v = num (w [j], 26);
			if (v < 0) die (path, i + 1, "%s: a firmware colour, 0-26", w [j]);
			if (k == 16) die (path, i + 1, "more than 16 colours");
			p->pal [k ++] = v;
		}
	}
	if (k != 16) die (path, 0, "16 colours (pens 0-15), it has %d", k);
}

/* tiles: any pen; sprites (from 1): see-through is a transparent pixel */
static int pen_of (Project *p, const unsigned char *c, int from) {
	int i, best = from, bd = 1 << 30;
	if (c [3] < 128) return 0;
	for (i = from; i < 16; i ++) {
		const unsigned char *q = cpc_rgb [p->pal [i]];
		int d = (c [0] - q [0]) * (c [0] - q [0]) + (c [1] - q [1]) * (c [1] - q [1]) + (c [2] - q [2]) * (c [2] - q [2]);
		if (d < bd) { bd = d; best = i; }
	}
	return best;
}

/* a mode 0 byte: two pixels (left, right). Pixel 0 holds pen bits 0 2 1 3
   in bits 7 5 3 1, pixel 1 in 6 4 2 0. */
static int m0_byte (int a, int b) {
	return ((a & 1) << 7) | ((a & 2) << 2) | ((a & 4) << 3) | ((a & 8) >> 2) |
	       ((b & 1) << 6) | ((b & 2) << 1) | ((b & 4) << 2) | ((b & 8) >> 3);
}

/* ====================================================================== */
/* Tiles: 2 bytes x 8 lines each                                           */
/* ====================================================================== */

void cpc_tiles_read (Project *p) {
	char path [1100];
	int w, h, ch, t, x, y;
	unsigned char *px;
	path_join (path, p->gfx, "tiles.png");
	px = stbi_load (path, &w, &h, &ch, 4);
	if (!px) die (path, 0, "can't read it as a PNG");
	if (w != 128 || h != 64) die (path, 0, "must be 128x64 (CPC: tiles of 4x8 mode 0 pixels), it is %dx%d", w, h);
	for (t = 0; t < 256; t ++)
		for (y = 0; y < 8; y ++)
			for (x = 0; x < 4; x += 2) {
				const unsigned char *a = px + (((t >> 5) * 8 + y) * w + (t & 31) * 4 + x) * 4;
				p->pat [t][y * 2 + x / 2] = m0_byte (pen_of (p, a, 0), pen_of (p, a + 4, 0));
			}
	/* pattern 0 is the blank one: the library fills it with pen 0 */
	for (x = 0; x < 16; x ++)
		if (p->pat [0][x]) die (path, 0, "tile 0 (the space) must be all pen 0");
	stbi_image_free (px);
}

/* ====================================================================== */
/* Sprites: 4 bytes x 16 lines a frame, pen 0 see-through                  */
/* ====================================================================== */

static unsigned char *spx;
static int sw, sh;

static void frame_pens (Project *p, int n, int mirror, unsigned char pens [16][8]) {
	int ox = (n & 15) * 8, oy = (n >> 4) * 16, x, y;
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 8; x ++) {
			int sx = mirror ? 7 - x : x;
			pens [y][x] = pen_of (p, spx + ((oy + y) * sw + ox + sx) * 4, 1);
		}
}

static unsigned char cfr [MAX_FRAMES][64];
static int ncfr, cftab [MAX_FRAMES], ncftab, cpc_dead;

static void cframe_out (Project *p, int n, int mirror) {
	unsigned char pens [16][8], b [64];
	int x, y, i;
	if (ncftab == MAX_FRAMES) die ("sprites.png", 0, "too many frames");
	frame_pens (p, n, mirror, pens);
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 8; x += 2) b [y * 4 + x / 2] = m0_byte (pens [y][x], pens [y][x + 1]);
	for (i = 0; i < ncfr; i ++) if (!memcmp (cfr [i], b, 64)) break;
	if (i == ncfr) memcpy (cfr [ncfr ++], b, 64);
	cftab [ncftab ++] = i;
}

static int frame_empty (Project *p, int n) {
	unsigned char pens [16][8];
	int x, y;
	frame_pens (p, n, 0, pens);
	for (y = 0; y < 16; y ++) for (x = 0; x < 8; x ++) if (pens [y][x]) return 0;
	return 1;
}

/* the frames that go out: the player's 0-5 and mirrored, then the
   figures the baddies use (and their mirrored ones) */
void cpc_sprites_conv (Project *p, int (*fig_index) (Project *, const char *)) {
	char path [1100];
	int ch, i, nf;
	path_join (path, p->gfx, "sprites.png");
	spx = stbi_load (path, &sw, &sh, &ch, 4);
	if (!spx) die (path, 0, "can't read it as a PNG");
	if (sw != 128 || sh % 16) die (path, 0, "must be 128 wide (CPC: 8x16 frames, 16 a row), rows of 16 lines");
	nf = (sh / 16) * 16;
	ncfr = ncftab = 0;
	for (i = 0; i < 6; i ++) cframe_out (p, i, 0);
	cpc_dead = !frame_empty (p, 5);
	for (i = 0; i < 6; i ++) cframe_out (p, i, 1);
	for (i = 0; i < p->nmap; i ++) {
		int j;
		for (j = 0; j < p->map [i].nen; j ++)
			if (!p->beh [p->map [i].en [j].beh].tiles)
				p->fig [fig_index (p, p->map [i].en [j].fig)].used = 1;
	}
	for (i = 0; i < p->nfig; i ++) {
		Figure *f = &p->fig [i];
		int k;
		if (!f->used) continue;
		if (f->first + 2 > nf) die (path, 0, "figure %s: frames %d-%d, the sheet has %d", f->name, f->first, f->first + 1, nf);
		f->out = ncftab;
		for (k = 0; k < 2; k ++) cframe_out (p, f->first + k, 0);
		if (f->face) for (k = 0; k < 2; k ++) cframe_out (p, f->first + k, 1);
	}
	stbi_image_free (spx);
}

/* ====================================================================== */
/* Sound effects for the WYZ player: a 3 byte frame each 50th of a second  */
/* (period low byte; period high nibble << 4 | volume; noise), 255 ends    */
/*                                                                         */
/*   sfx NAME [priority]                                                   */
/*       tone  FRAMES PITCH [SLIDE] [vVOLUME] [vsVOLSLIDE]                 */
/*       noise FRAMES NOISE [SLIDE] [vVOLUME] [vsVOLSLIDE]                 */
/*       rest  FRAMES                                                      */
/*                                                                         */
/* PITCH: Hz (440) or the sound chip's period (p284: 1 high to 4095 low,   */
/* Hz = 62500 / period). NOISE: the noise period, 1-31. SLIDE: added to    */
/* the period (or noise) every frame. VOLUME 0-15 (15 if not given);       */
/* VOLSLIDE added to it every frame.                                       */
/* ====================================================================== */

int cpc_pitch (const char *s) {
	double v;
	if (*s == 'p' || *s == 'P') v = atof (s + 1);
	else {
		double hz = atof (s);
		if (hz <= 0) return -1;
		v = 62500.0 / hz + 0.5;
	}
	if (v < 1) v = 1;
	if (v > 4095) v = 4095;
	return (int) v;
}

/* one effect, frame by frame */
int cpc_sfx_frames (const Sfx *s, unsigned char *o, int max) {
	int i, k, n = 0;
	for (i = 0; i < s->nsteps; i ++) {
		const SfxStep *st = &s->step [i];
		int per = st->period, vol = st->vol, nz = 0;
		for (k = 0; k < st->frames && n + 3 <= max; k ++) {
			int pp, vv;
			if (st->flags & 2) { o [n ++] = 0; o [n ++] = 0; o [n ++] = 0; continue; }
			pp = per < 0 ? 0 : per > 4095 ? 4095 : per;
			vv = vol < 0 ? 0 : vol > 15 ? 15 : vol;
			if (st->flags & 1) { nz = pp < 1 ? 1 : pp > 31 ? 31 : pp; pp = 0; }
			if ((pp & 255) == 255) pp ^= 1;         /* 255 would end it */
			o [n ++] = pp & 255;
			o [n ++] = ((pp >> 8) << 4) | vv;
			o [n ++] = nz;
			per += st->slide;
			vol += st->vslide;
		}
	}
	return n;
}

/* EFECTOn and TABLA_EFECTOS for the player, sfx_prio for the engine */
void cpc_sfx_write (Project *p, FILE *f) {
	int i;
	unsigned char b [4096];
	fprintf (f, "\t._sfx_prio\n");
	for (i = 0; i < p->nsfx; i ++) fprintf (f, "\t\tdefb %d\n", p->sfx [i].prio);
	fprintf (f, "\t.TABLA_EFECTOS\n");
	for (i = 0; i < p->nsfx; i ++) fprintf (f, "\t\tdefw EFECTO%d\n", i);
	for (i = 0; i < p->nsfx; i ++) {
		int n = cpc_sfx_frames (&p->sfx [i], b, sizeof b - 1);
		fprintf (f, "\t.EFECTO%d\t\t\t\t; %s\n", i, p->sfx [i].name);
		b [n ++] = 255;
		{
			int j;
			for (j = 0; j < n; j ++) {
				if (j % 15 == 0) fprintf (f, "%s\t\tdefb ", j ? "\n" : "");
				else fputc (',', f);
				fprintf (f, "%d", b [j]);
			}
			fputc ('\n', f);
		}
	}
}

/* ====================================================================== */
/* The songs: the title (sound/title.wyz, if there is one) and the silent  */
/* one the effects play over (engine/cpc/empty.wyz), each a .mus packed    */
/* with ZX0; the instruments are the title's.                              */
/* ====================================================================== */


static void zx0 (Buf *in, Buf *out) {
	int n, delta;
	unsigned char *c = compress (optimize (in->b, in->n, 0, MAX_OFFSET_ZX0), in->b, in->n, 0, FALSE, TRUE, &n, &delta);
	buf_addn (out, c, n);
	free (c);
}

void cpc_songs (Project *p) {
	char path [1100];
	Buf mus = {0}, e = {0};
	FILE *f;
	p->song.n = 0; p->song_empty.n = 0; p->song_ins.n = 0;
	p->mus_max = 0;
	path_join (path, p->dir, "sound/title.wyz");
	f = fopen (path, "rb");
	if (f) {
		fclose (f);
		wyz_convert (path, &mus, &p->song_ins);
		zx0 (&mus, &p->song);
		p->mus_max = mus.n;
	}
	path_join (path, p->engine, "cpc/empty.wyz");
	wyz_convert (path, &e, p->song.n ? 0 : &p->song_ins);
	zx0 (&e, &p->song_empty);
	if (e.n > p->mus_max) p->mus_max = e.n;
	free (mus.b); free (e.b);
}

/* ====================================================================== */
/* Keys: the CPC keyboard matrix (line, bit) of a config.h KEY_ value      */
/* ====================================================================== */

static const char *cpc_keys [10] = {
	/* line 0..9, bits 0..7; \1-\5 cursor keys and such, see below */
	"\1\2\3\0\0\0\0\0", "\4\0\0\0\0\0\0\0", "\0[\r]\0\0\\\0", "^-@P;:/.", "09OILKM,",
	"87UYHJN ", "65RTGFBV", "43EWSDCX", "12\0Q\0A\0Z", "\0\0\0\0\0\0\0\0"
};

/* KC value: (0x40 | line) << 8 | bit mask; 0 if not on the keyboard */
int cpc_key (int c) {
	int l, b;
	if (c >= 'a' && c <= 'z') c -= 32;
	if (c == 10) c = 13;
	for (l = 0; l < 10; l ++)
		for (b = 0; b < 8; b ++)
			if (cpc_keys [l][b] && cpc_keys [l][b] == c) return ((0x40 | l) << 8) | (1 << b);
	return 0;
}

/* ====================================================================== */
/* Snapshot and tape                                                       */
/* ====================================================================== */

/* a 64K v3 snapshot with bin at addr, starting at pc (ROMs off, IM 1),
   the values cpctbin2sna writes */
void cpc_sna_write (const char *path, const unsigned char *bin, int n, int addr, int pc) {
	static unsigned char h [256], ram [65536];
	static const unsigned char inks [17] = { 4, 10, 19, 12, 11, 20, 21, 13, 6, 30, 31, 7, 18, 25, 10, 7, 4 };
	static const unsigned char crtc [18] = { 63, 32, 42, 142, 38, 0, 24, 30, 0, 7, 0, 0, 48, 0, 192, 0, 63, 40 };
	FILE *f;
	memset (h, 0, sizeof h);
	memset (ram, 0, sizeof ram);
	memcpy (h, "MV - SNA", 8);
	h [0x10] = 3;
	h [0x11] = 0x0c; h [0x12] = 0xff;           /* AF */
	h [0x13] = 0xff; h [0x14] = 0xb0;           /* BC */
	h [0x15] = 0x40; h [0x16] = 0x00;           /* DE */
	h [0x17] = 0xff; h [0x18] = 0xab;           /* HL */
	h [0x1b] = 0; h [0x1c] = 0;                 /* IFF1 IFF2: off, the game sets its own */
	h [0x21] = 0x00; h [0x22] = 0xc0;           /* SP */
	h [0x23] = pc & 255; h [0x24] = pc >> 8;    /* PC */
	h [0x25] = 1;                               /* IM 1 */
	h [0x2e] = 15;
	memcpy (h + 0x2f, inks, 17);
	h [0x40] = 0x8c;                            /* mode 0, ROMs off */
	h [0x42] = 13;
	memcpy (h + 0x43, crtc, 18);
	h [0x56] = 63; h [0x57] = 0; h [0x58] = 0; h [0x59] = 130;
	h [0x5a] = 7; h [0x5b + 7] = 63;
	h [0x6b] = 64; h [0x6c] = 0;                /* 64K */
	if (addr + n > 65536) n = 65536 - addr;
	memcpy (ram + addr, bin, n);
	f = fopen (path, "wb");
	if (!f) die (path, 0, "can't write it");
	fwrite (h, 1, 256, f);
	fwrite (ram, 1, 65536, f);
	fclose (f);
}

/* CDT (TZX) turbo blocks in the CPC firmware's format (cpc2cdt by
   CNGSoft, 1000 baud): 256-byte chunks with an early CRC-16-CCITT */
static void put2 (FILE *f, int v) { fputc (v & 255, f); fputc ((v >> 8) & 255, f); }

static void record11 (FILE *f, const unsigned char *t, int first, int l, int pause) {
	int bit = (3500000 / 3 + 500) / 1000, p = 0, n, k;
	fputc (0x11, f);
	put2 (f, bit * 2); put2 (f, bit); put2 (f, bit); put2 (f, bit); put2 (f, bit * 2);
	put2 (f, 4096);                             /* pilot pulses */
	fputc (8, f);
	put2 (f, pause);
	n = 1 + ((l + 255) / 256) * 258 + 4;
	fputc (n & 255, f); fputc ((n >> 8) & 255, f); fputc ((n >> 16) & 255, f);
	fputc (first, f);
	while (l > 0) {
		unsigned char chunk [256];
		int crc = 0xFFFF;
		memset (chunk, 0, 256);
		memcpy (chunk, t + p, l < 256 ? l : 256);
		fwrite (chunk, 1, 256, f);
		for (k = 0; k < 256; k ++) {
			int x = (chunk [k] << 8) + 1;
			while (x & 0xFF) {
				if ((x ^ crc) & 0x8000) crc = ((crc ^ 0x0810) << 1) + 1;
				else crc <<= 1;
				x <<= 1;
			}
		}
		crc = ~crc;
		fputc ((crc >> 8) & 255, f);
		fputc (crc & 255, f);
		l -= 256; p += 256;
	}
	for (k = 0; k < 4; k ++) fputc (255, f);
}

/* one binary file (type 2, load and run at addr) on a fresh tape: RUN" */
void cpc_cdt_write (const char *path, const char *name, const unsigned char *bin, int n, int addr, int run) {
	unsigned char head [64];
	FILE *f = fopen (path, "wb");
	int blk = 1, off = 0, load = addr;
	if (!f) die (path, 0, "can't write it");
	fwrite ("ZXTape!\032\001\000\040\000\012", 1, 13, f);
	memset (head, 0, sizeof head);
	{
		int i;
		for (i = 0; i < 16 && name [i]; i ++) head [i] = toupper ((unsigned char) name [i]);
	}
	head [0x12] = 2;
	head [0x18] = n & 255; head [0x19] = n >> 8;
	head [0x1A] = run & 255; head [0x1B] = run >> 8;
	do {
		int l = n - off > 0x800 ? 0x800 : n - off;
		int last = off + l >= n;
		head [0x10] = blk;
		head [0x11] = last ? 0xFF : 0;
		head [0x13] = l & 255; head [0x14] = l >> 8;
		head [0x15] = load & 255; head [0x16] = load >> 8;
		head [0x17] = blk == 1 ? 0xFF : 0;
		record11 (f, head, 44, 28, 16);
		record11 (f, bin + off, 22, l, last ? 10240 : 2560);
		off += l; load += l; blk ++;
	} while (off < n);
	fclose (f);
}

int cpc_hw_ink (int fw) { return cpc_hw [fw % 27]; }
int cpc_has_dead (void) { return cpc_dead; }
int cpc_nframes (void) { return ncftab; }
void cpc_frames_write (FILE *f) {
	int i, j;
	fprintf (f, "\t._spr_empty\n\t\tdefw 0\n");
	fprintf (f, "\t._sprite_frames\n");
	for (i = 0; i < ncfr; i ++) {
		for (j = 0; j < 64; j ++) {
			if (j % 16 == 0) fprintf (f, "%s\t\tdefb ", j ? "\n" : "");
			else fputc (',', f);
			fprintf (f, "%d", cfr [i][j]);
		}
		fputc ('\n', f);
	}
	fprintf (f, "\t._sprite_ftab\n");
	for (i = 0; i < ncftab; i ++) fprintf (f, "\t\tdefw _sprite_frames + %d\n", cftab [i] * 64);
}
