/*
 * TOTETE tools - art.c
 * Block art: gfx/art/NAME.png, a piece drawn with the ROM block graphics
 * (CHR$ 128-143, tiles 152-167): each 8x8 cell four 4x4 quarters, two
 * colours a cell, transparent (alpha) where nothing is drawn. Rooms (and
 * the script's DRAW) place a piece with
 *     art NAME X Y
 * and story screens take its cells (stc.c).
 *
 * Stored as a BLK stream (the engine's blk_draw, printer.h): the piece's
 * width, then ops of a byte, row after row:
 *     00nnnnnn            skip n+1 cells (transparent)
 *     01nnnnnn ...        n+1 cells in the current colour: their block
 *                         codes, two a byte (the first in the high nibble)
 *     11nnnnnn ATTR ...   the same in a new colour
 *     10nnnnnn            the last cell n+1 more times (n >= 2)
 *     80                  the end
 * Before encoding each cell takes the form that keeps the colour of the
 * one before: (code, ink, paper) draws as (15 - code, paper, ink), and a
 * cell of one colour has any ink.
 * A piece used by one "art" line goes in the room, after the object (and
 * COMPRESS_ROOMS packs it with the room); used by more, it is stored once
 * (art_off) and the object says which.
 *     X Y 4 W ops...      a piece in place          (room objects)
 *     X Y 3 N             shared piece N
 */
#include <stdlib.h>
#include <string.h>
#include "totete.h"
#include "vendor/stb_image.h"

static const unsigned char zx [16][3] = {
	{0,0,0},{0,0,205},{205,0,0},{205,0,205},{0,205,0},{0,205,205},{205,205,0},{205,205,205},
	{0,0,0},{0,0,255},{255,0,0},{255,0,255},{0,255,0},{0,255,255},{255,255,0},{255,255,255} };

/* 1 if the game's engine draws block art (a game's own engine/ copy may
   be older than these tools) */
int art_engine (Project *p) {
	char path [1100];
	Lines ls;
	int i;
	path_join (path, p->engine, "printer.h");
	if (!lines_read (&ls, path)) return 0;
	for (i = 0; i < ls.n; i ++) if (strstr (ls.l [i], "void blk_draw")) return 1;
	return 0;
}

void art_reset (Project *p) {
	int i;
	for (i = 0; i < p->nart; i ++) free (p->art [i].enc.b);
	p->nart = p->nshared = p->art_used = 0;
}

static int zx_colour (const unsigned char *c) {
	int i, best = 0, bd = 1 << 30;
	for (i = 0; i < 16; i ++) {
		int d = (c [0] - zx [i][0]) * (c [0] - zx [i][0]) + (c [1] - zx [i][1]) * (c [1] - zx [i][1])
		      + (c [2] - zx [i][2]) * (c [2] - zx [i][2]);
		if (d < bd) { bd = d; best = i; }
	}
	return best;
}

/* the piece NAME (loaded once); its index */
int art_load (Project *p, const char *name, const char *file, int line) {
	char path [1100], rel [200];
	int i, w, h, ch, cx, cy;
	unsigned char *px;
	Art *a;
	for (i = 0; i < p->nart; i ++) if (!strcmp (p->art [i].name, name)) return i;
	if (p->cpc) die (file, line, "art: Spectrum games only (the ROM block graphics)");
	if (!art_engine (p)) die (file, line, "art: this game's engine (its own engine/ folder) is older than block art; copy the new engine in");
	if (p->nart == MAX_ART) die (file, line, "art: %d pieces at most", MAX_ART);
	snprintf (rel, sizeof rel, "art/%s.png", name);
	path_join (path, p->gfx, rel);
	px = stbi_load (path, &w, &h, &ch, 4);
	if (!px) die (file, line, "art %s: can't read gfx/%s", name, rel);
	if (w % 8 || h % 8 || w > 256 || h > 192 || !w || !h)
		die (file, line, "gfx/%s: %dx%d, must be whole cells (8x8), 256x192 at most", rel, w, h);
	a = &p->art [p->nart];
	memset (a, 0, sizeof (Art));
	snprintf (a->name, sizeof a->name, "%s", name);
	a->w = w / 8; a->h = h / 8; a->idx = -1;
	for (cy = 0; cy < a->h; cy ++)
		for (cx = 0; cx < a->w; cx ++) {
			int q, qc [4], nt = 0, cols [2], nc = 0, br = -1, code = 0, x, y;
			for (q = 0; q < 4; q ++) {          /* TL TR BL BR: each one colour */
				int x0 = cx * 8 + (q & 1) * 4, y0 = cy * 8 + (q >> 1) * 4, c0 = -2;
				for (y = 0; y < 4; y ++)
					for (x = 0; x < 4; x ++) {
						unsigned char *c = px + ((y0 + y) * w + x0 + x) * 4;
						int k = c [3] < 128 ? -1 : zx_colour (c);
						if (c0 == -2) c0 = k;
						else if (k != c0)
							die (file, line, "gfx/%s: the cell at column %d, row %d: each 4x4 quarter must be one colour", rel, cx, cy);
					}
				qc [q] = c0;
				if (c0 < 0) nt ++;
			}
			if (nt == 4) { a->cell [cy * 32 + cx] = -1; continue; }
			if (nt) die (file, line, "gfx/%s: the cell at column %d, row %d is partly transparent", rel, cx, cy);
			for (q = 0; q < 4; q ++) {
				int k = qc [q] & 7, j;
				if (k && br < 0) br = qc [q] >> 3;
				else if (k && br != qc [q] >> 3)
					die (file, line, "gfx/%s: the cell at column %d, row %d mixes bright and not bright", rel, cx, cy);
				for (j = 0; j < nc; j ++) if (cols [j] == k) break;
				if (j == nc) {
					if (nc == 2) die (file, line, "gfx/%s: the cell at column %d, row %d has more than two colours", rel, cx, cy);
					cols [nc ++] = k;
				}
			}
			if (br < 0) br = 0;
			/* ROM code bits: 1 top right, 2 top left, 4 bottom right, 8 bottom left */
			if (nc == 2) {
				static const int bit [4] = { 2, 1, 8, 4 };
				for (q = 0; q < 4; q ++) if ((qc [q] & 7) == cols [1]) code |= bit [q];
			} else cols [1] = cols [0];
			a->cell [cy * 32 + cx] = code | cols [1] << 4 | cols [0] << 7 | br << 10;
		}
	stbi_image_free (px);
	{       /* the stream, for the piece's own rows */
		short c [24 * 32];
		for (cy = 0; cy < a->h; cy ++)
			for (cx = 0; cx < a->w; cx ++) c [cy * a->w + cx] = a->cell [cy * 32 + cx];
		art_encode (c, a->w, a->h, &a->enc);
	}
	return p->nart ++;
}

/* cell v drawn in colour attr: its code, or -1 if it can't be */
static int can (int v, int attr) {
	int code = v & 15, ink = (v >> 4) & 7, pap = (v >> 7) & 7, br = (v >> 10) & 1;
	if (v < 0 || attr < 0) return -1;
	if (code == 15) { code = 0; pap = ink; }
	if (((attr >> 6) & 1) != br || (attr & 0x80)) return -1;
	if (code == 0) return ((attr >> 3) & 7) == pap ? 0 : -1;
	if ((attr & 7) == ink && ((attr >> 3) & 7) == pap) return code;
	if ((attr & 7) == pap && ((attr >> 3) & 7) == ink) return 15 - code;
	return -1;
}

/* the colours cell v can be drawn in */
static int forms (int v, int *attrs) {
	int code = v & 15, ink = (v >> 4) & 7, pap = (v >> 7) & 7, br = (v >> 10) & 1, i;
	if (code == 15) { code = 0; pap = ink; }
	if (code == 0) {
		attrs [0] = pap | pap << 3 | br << 6;
		for (i = 0; i < 8; i ++) attrs [i + 1] = i | pap << 3 | br << 6;
		return 9;
	}
	attrs [0] = ink | pap << 3 | br << 6;
	attrs [1] = pap | ink << 3 | br << 6;
	return 2;
}

/* cells: w x h (rows of w), -1 transparent */
void art_encode (const short *cells, int w, int h, Buf *out) {
	int n = w * h, i = 0, cur = -1, lastc = -1, lasta = -1;
	while (n && cells [n - 1] < 0) n --;
	buf_add (out, w);
	while (i < n) {
		int k = 0, a, j;
		if (cells [i] < 0) {
			while (i < n && cells [i] < 0 && k < 64) { i ++; k ++; }
			buf_add (out, k - 1);
			continue;
		}
		if (lastc >= 0)
			while (i + k < n && k < 64 && can (cells [i + k], lasta) == lastc) k ++;
		if (k >= 3) { buf_add (out, 0x80 | (k - 1)); i += k; continue; }
		/* a run in one colour: the current one if it can, else the one
		   that goes furthest */
		if (can (cells [i], cur) >= 0) a = cur;
		else {
			int at [9], na = forms (cells [i], at), best = -1, bl = -1, f;
			for (f = 0; f < na; f ++) {
				int l = 0;
				while (i + l < n && l < 64 && can (cells [i + l], at [f]) >= 0) l ++;
				if (l > bl) { bl = l; best = at [f]; }
			}
			a = best;
		}
		k = 0;
		while (i + k < n && k < 64 && can (cells [i + k], a) >= 0) {
			if (k > 0) {        /* 4 alike from here: leave them to a repeat */
				int c0 = can (cells [i + k], a);
				for (j = 1; j < 4 && i + k + j < n && can (cells [i + k + j], a) == c0; j ++) ;
				if (j == 4) break;
			}
			k ++;
		}
		buf_add (out, (a == cur ? 0x40 : 0xC0) | (k - 1));
		if (a != cur) buf_add (out, a);
		for (j = 0; j < k; j += 2) {
			int hi = can (cells [i + j], a), lo = j + 1 < k ? can (cells [i + j + 1], a) : 0;
			buf_add (out, hi << 4 | lo);
		}
		cur = a; lasta = a; lastc = can (cells [i + k - 1], a);
		i += k;
	}
	buf_add (out, 0x80);
}

/* the block tiles a stream draws */
static void stream_tiles (const unsigned char *s, unsigned char *tiles) {
	int last = -1;
	s ++;
	while (*s != 0x80) {
		int op = *s ++, n = (op & 63) + 1, j;
		if ((op & 0xC0) == 0) continue;
		if ((op & 0xC0) == 0x80) { if (last >= 0) tiles [152 + last] = 1; continue; }
		if ((op & 0xC0) == 0xC0) s ++;
		for (j = 0; j < n; j ++) {
			last = j & 1 ? s [j / 2] & 15 : s [j / 2] >> 4;
			tiles [152 + last] = 1;
		}
		s += (n + 1) / 2;
	}
}

/* "art NAME X Y" lines in rooms.txt and script.txt: how often each piece
   is used decides where it is stored */
void art_prescan (Project *p) {
	static const char *files [2] = { "rooms.txt", "script.txt" };
	int f, i, j;
	for (f = 0; f < 2; f ++) {
		char path [1100];
		Lines ls;
		path_join (path, p->gfx, files [f]);
		if (!lines_read (&ls, path)) continue;
		for (i = 0; i < ls.n; i ++) {
			char copy [1024], *w [16];
			int n;
			snprintf (copy, sizeof copy, "%s", ls.l [i]);
			n = split (copy, w, 16);
			for (j = 0; j + 1 < n; j ++) {
				if (w [j][0] == '#') break;
				if (!strcmp (w [j], "art")) p->art [art_load (p, w [j + 1], path, i + 1)].refs ++;
			}
		}
	}
}

/* a room object "art NAME X Y" (or the script's DRAW); 4 words used */
int art_obj (Project *p, char **w, int nw, Buf *out, unsigned char *tiles,
             const char *file, int line, int maxrow) {
	int k, x, y;
	Art *a;
	if (nw < 4) die (file, line, "art NAME X Y");
	k = art_load (p, w [1], file, line);
	a = &p->art [k];
	x = num (w [2], 31); y = num (w [3], maxrow - 1);
	if (x < 0 || y < 0 || x + a->w > 32 || y + a->h > maxrow)
		die (file, line, "art %s (%dx%d cells) at %s %s: outside the screen", a->name, a->w, a->h, w [2], w [3]);
	buf_add (out, x); buf_add (out, y);
	if (a->refs >= 2) {
		if (a->idx < 0) a->idx = p->nshared ++;
		buf_add (out, 3); buf_add (out, a->idx);
	} else {
		buf_add (out, 4);
		buf_addn (out, a->enc.b, a->enc.n);
	}
	stream_tiles (a->enc.b, tiles);
	p->art_used = 1;
	return 4;
}

/* the shared pieces (art_off), in assets.h's #asm */
void art_write (Project *p, FILE *f) {
	int i, k;
	if (!p->nshared) return;
	fprintf (f, "\t._art_off\n");
	for (k = 0; k < p->nshared; k ++)
		for (i = 0; i < p->nart; i ++)
			if (p->art [i].idx == k) fprintf (f, "\t\tdefw art_%d\n", k);
	for (k = 0; k < p->nshared; k ++)
		for (i = 0; i < p->nart; i ++)
			if (p->art [i].idx == k) {
				int j;
				fprintf (f, "\t.art_%d\t\t\t\t; %s\n\t\tdefb ", k, p->art [i].name);
				for (j = 0; j < p->art [i].enc.n; j ++) fprintf (f, "%s%d", j ? (j % 24 ? ", " : "\n\t\tdefb ") : "", p->art [i].enc.b [j]);
				fprintf (f, "\n");
			}
}
