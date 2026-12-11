/*
 * TOTETE tools - stc.c
 * gfx/stories.txt (optional): cutscenes, title screens, endings. Compiled
 * to build/stories.h for engine/story.h, which is only in the game if
 * there are stories (USE_STORIES).
 *
 *   story NAME ... end          what happens, a line a step:
 *     cls                         the screen blank
 *     text ROW COL ATTR "s"       a text at once ("|" goes down a line)
 *     type ROW COL ATTR "s"       typed, a letter every 2 frames
 *     centre ROW ATTR "s"         a text centred on its row; ctype: typed
 *     wait N                      N frames (50 a second on the Spectrum)
 *     key                         until a key is pressed
 *     sound NAME                  an effect of sound/sfx.txt
 *     draw SCREEN                 a screen (below)
 *     move FIGURE R0 C0 R1 C1 D   a figure (below) goes a cell every D
 *                                 frames from (R0,C0) to (R1,C1)
 *     stars N                     N dots of random colours
 *     flash ROW "s" ROW "s"       two centred lines whose ink cycles until
 *                                 a key
 *     lives ROW COL ATTR          the lives left (2 figures)
 *     bylives ROW COL ATTR "s0" "s1"...   the text of the lives left (the
 *                                 last one for that many or more)
 *     stripes STEP TILE1 TILE2    rows of 4 cells of TILE1 on random
 *                                 flashing papers and 4 of TILE2 (0: none),
 *                                 every STEP rows: a hyperspace
 *     hud                         the HUD again (hud.h)
 *     border N                    the border colour (Spectrum)
 *     call STORY                  another story, and back
 *     flag N V                    the script flag N = V
 *
 *   screen NAME ... end         cells, drawn by "draw":
 *     char X Y TILE ATTR | rect X Y TILE ATTR X2 Y2 |
 *     strip X Y ATTR TILE TILE... | png FILE (gfx/FILE, 256 x 192, two
 *     colours a cell, each cell one of the tiles: Spectrum only) |
 *     art NAME X Y (gfx/art/NAME.png, block art: art.c)
 *   The block cells (tiles 152-167) of a screen may go out as one piece of
 *   block art (op 14), where that is smaller.
 *
 *   figure NAME W H ... end     H lines of W cells TILE/ATTR, for "move";
 *   figure NAME from SCREEN X Y W H     or cut from a screen
 *
 *   title STORY | won STORY | over STORY    the title screen, the end of
 *                                 a won game, game over: these stories
 *                                 instead of title.h / ending.h
 *
 * The script plays one with STORY NAME (scc.c). The bytecode: see
 * engine/story.h.
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "totete.h"
#include "vendor/stb_image.h"

#define MAXS 64

typedef struct {
	char name [32];
	unsigned short tile [24][32];       /* 0x8000: nothing there */
	unsigned char attr [24][32];
	int off;                            /* its ops in the data, once */
	int used;                           /* drawn by a story (else not stored) */
	int line;
} Screen;

typedef struct {
	char name [32];
	int w, h;
	unsigned char t [64], a [64];
} Fig;

static Screen *scr;
static int nscr;
static Fig fig [MAXS];
static int nfig;
static char sname [MAXS][32];
static int nst;
static const char *F;
static int L;

static int word_num (const char *s, int max, const char *what) {
	int v = num (s, max);
	if (v < 0) die (F, L, "%s: a number 0-%d, not \"%s\"", what, max, s);
	return v;
}

static int find (const char *n, char names [][32], int count, int stride) {
	int i;
	for (i = 0; i < count; i ++)
		if (!strcmp ((char *) names + i * stride, n)) return i;
	return -1;
}

static int screen_find (const char *n) {
	int i;
	for (i = 0; i < nscr; i ++) if (!strcmp (scr [i].name, n)) return i;
	return -1;
}

static int fig_find (const char *n) {
	int i;
	for (i = 0; i < nfig; i ++) if (!strcmp (fig [i].name, n)) return i;
	return -1;
}

int story_index (Project *p, const char *n) {
	int i;
	(void) p;
	for (i = 0; i < nst; i ++) if (!strcmp (sname [i], n)) return i;
	return -1;
}

/* "text" -> text, its letters checked */
static const char *unquote (char *s) {
	int n = strlen (s), i;
	if (n < 2 || s [0] != '"' || s [n - 1] != '"') die (F, L, "a text goes in quotes: \"...\"");
	s [n - 1] = 0;
	for (i = 1; s [i]; i ++)
		if ((unsigned char) s [i] < 32 || (unsigned char) s [i] > 127)
			die (F, L, "\"%s\": only the letters of the font (ASCII 32-127)", s + 1);
	return s + 1;
}

static void add_text (Buf *b, int op, int r, int c, int a, const char *s) {
	int n = strlen (s);
	if (n > 255) die (F, L, "a text of 255 letters at most");
	buf_add (b, op); buf_add (b, r); buf_add (b, c); buf_add (b, a); buf_add (b, n);
	buf_addn (b, (const unsigned char *) s, n);
}

/* a 256 x 192 PNG into the screen's cells: each cell must be one of the
   tiles (ink or paper either way round) */
static void screen_png (Project *p, Screen *s, const char *file) {
	static const unsigned char zx [16][3] = {
		{0,0,0},{0,0,205},{205,0,0},{205,0,205},{0,205,0},{0,205,205},{205,205,0},{205,205,205},
		{0,0,0},{0,0,255},{255,0,0},{255,0,255},{0,255,0},{0,255,255},{255,255,0},{255,255,255} };
	char path [1100];
	int w, h, ch, cx, cy, x, y, i;
	unsigned char *px;
	if (p->cpc) die (F, L, "png: Spectrum games only");
	path_join (path, p->gfx, file);
	px = stbi_load (path, &w, &h, &ch, 3);
	if (!px) die (F, L, "%s: can't read it as a PNG", file);
	if (w != 256 || h != 192) die (F, L, "%s: must be 256x192", file);
	for (cy = 0; cy < 24; cy ++)
		for (cx = 0; cx < 32; cx ++) {
			int q [8][8], cnt [16] = {0}, a = -1, b = -1, br = 0, t, found = -1, ink = 0, pap = 0;
			for (y = 0; y < 8; y ++)
				for (x = 0; x < 8; x ++) {
					unsigned char *c = px + ((cy * 8 + y) * 256 + cx * 8 + x) * 3;
					int best = 0, bd = 1 << 30;
					for (i = 0; i < 16; i ++) {
						int d = (c [0] - zx [i][0]) * (c [0] - zx [i][0]) + (c [1] - zx [i][1]) * (c [1] - zx [i][1])
						      + (c [2] - zx [i][2]) * (c [2] - zx [i][2]);
						if (d < bd) { bd = d; best = i; }
					}
					if ((best & 7) && best >= 8) br = 1;
					q [y][x] = best & 7;
					cnt [best & 7] ++;
				}
			for (i = 0; i < 8; i ++) if (cnt [i] && (a < 0 || cnt [i] > cnt [a])) a = i;
			for (i = 0; i < 8; i ++) if (cnt [i] && i != a && (b < 0 || cnt [i] > cnt [b])) b = i;
			if (b < 0) {                            /* one colour */
				if (a) { s->tile [cy][cx] = 0; s->attr [cy][cx] = a * 8 + 64 * br; }
				continue;
			}
			for (t = 0; t < 256 && found < 0; t ++) {
				int k;
				for (k = 0; k < 2 && found < 0; k ++) {
					int in = k ? b : a, pa = k ? a : b, ok = 1;
					for (y = 0; y < 8 && ok; y ++)
						for (x = 0; x < 8 && ok; x ++) {
							int on = (p->cells [t][y] >> (7 - x)) & 1;
							int c = q [y][x] == in ? 1 : q [y][x] == pa ? 0 : 1;
							if (on != c) ok = 0;
						}
					if (ok) { found = t; ink = in; pap = pa; }
				}
			}
			if (found < 0) die (F, L, "%s: the cell at column %d, row %d is not one of the tiles (draw it in gfx/tiles.png first)", file, cx, cy);
			s->tile [cy][cx] = found;
			s->attr [cy][cx] = ink + 8 * pap + 64 * br;
		}
	stbi_image_free (px);
}

/* a screen's cells as ops: STRIP (a row of one colour) where shorter,
   RUNS for the rest; then END */
static void screen_ops (Screen *s, Buf *b) {
	Buf runs = {0};
	int nr = 0, x, y, i;
	for (y = 0; y < 24; y ++) {
		x = 0;
		while (x < 32) {
			int a, x2, nseg, k;
			if (s->tile [y][x] & 0x8000) { x ++; continue; }
			a = s->attr [y][x];
			x2 = x;
			while (1) {
				if (x2 + 1 < 32 && !(s->tile [y][x2 + 1] & 0x8000) && s->attr [y][x2 + 1] == a) { x2 ++; continue; }
				/* 1 or 2 empty cells, then the same colour (black paper only) */
				if (!(a & 0x38)) {
					for (k = 2; k <= 3; k ++)
						if (x2 + k < 32 && !(s->tile [y][x2 + k] & 0x8000) && s->attr [y][x2 + k] == a) {
							int j, empty = 1;
							for (j = 1; j < k; j ++) if (!(s->tile [y][x2 + j] & 0x8000)) empty = 0;
							if (empty) break;
						}
					if (k <= 3) { x2 += k; continue; }
				}
				break;
			}
			nseg = 0;
			for (i = x; i <= x2; ) {
				int n = 1;
				if (s->tile [y][i] & 0x8000) { i ++; continue; }
				while (i + n <= x2 && s->tile [y][i + n] == s->tile [y][i] && s->attr [y][i + n] == s->attr [y][i]) n ++;
				nseg ++; i += n;
			}
			if (5 + (x2 - x + 1) < 5 * nseg) {
				buf_add (b, 0x0E); buf_add (b, y); buf_add (b, x); buf_add (b, x2 - x + 1); buf_add (b, a);
				for (i = x; i <= x2; i ++) buf_add (b, (s->tile [y][i] & 0x8000) ? 0 : s->tile [y][i]);
			} else {
				for (i = x; i <= x2; ) {
					int n = 1;
					if (s->tile [y][i] & 0x8000) { i ++; continue; }
					while (i + n <= x2 && s->tile [y][i + n] == s->tile [y][i] && s->attr [y][i + n] == s->attr [y][i]) n ++;
					buf_add (&runs, y); buf_add (&runs, i); buf_add (&runs, n);
					buf_add (&runs, s->tile [y][i]); buf_add (&runs, s->attr [y][i]);
					nr ++; i += n;
				}
			}
			x = x2 + 1;
		}
	}
	for (i = 0; i < nr; i += 255) {
		int k = nr - i > 255 ? 255 : nr - i;
		buf_add (b, 0x04); buf_add (b, k);
		buf_addn (b, runs.b + i * 5, k * 5);
	}
	buf_add (b, 0);
	free (runs.b);
}

/* the same, the block cells (tiles 152-167, no FLASH) as one piece of
   block art (14 r c stream; art.c) after the rest (whose strips may span
   them: the art goes over) */
static void screen_ops_blk (Screen *s, Buf *b) {
	int x, y, x0 = 32, y0 = 24, x1 = -1, y1 = -1;
	Screen rest = *s;
	for (y = 0; y < 24; y ++)
		for (x = 0; x < 32; x ++) {
			int t = s->tile [y][x];
			if ((t & 0x8000) || t < 152 || t > 167 || (s->attr [y][x] & 0x80)) continue;
			if (x < x0) x0 = x;
			if (x > x1) x1 = x;
			if (y < y0) y0 = y;
			if (y > y1) y1 = y;
			rest.tile [y][x] = 0x8000;
		}
	screen_ops (&rest, b);
	if (x1 >= 0) {
		short c [24 * 32];
		int w = x1 - x0 + 1;
		b->n --;                        /* (its END: after the art) */
		for (y = y0; y <= y1; y ++)
			for (x = x0; x <= x1; x ++) {
				int t = s->tile [y][x], a = s->attr [y][x];
				c [(y - y0) * w + x - x0] = (rest.tile [y][x] & 0x8000) && !(t & 0x8000)
					? (t - 152) | (a & 7) << 4 | ((a >> 3) & 7) << 7 | ((a >> 6) & 1) << 10 : -1;
			}
		buf_add (b, 0x14); buf_add (b, y0); buf_add (b, x0);
		art_encode (c, w, y1 - y0 + 1, b);
		buf_add (b, 0);
	}
}

static void keep_tile (Project *p, int t) {
	if (t >= 0 && t < 256) p->tile_keep [t] = 1;
}

/* the names of the stories (a first pass, so a story may call a later one) */
static void names_pass (Lines *ls) {
	int i;
	nst = 0;
	for (i = 0; i < ls->n; i ++) {
		char copy [1024], *w [8];
		int n;
		snprintf (copy, sizeof copy, "%s", ls->l [i]);
		n = split (copy, w, 8);
		L = i + 1;
		if (n >= 2 && !strcmp (w [0], "story")) {
			if (nst == MAXS) die (F, L, "%d stories at most", MAXS);
			if (find (w [1], sname, nst, 32) >= 0) die (F, L, "a second story %s", w [1]);
			snprintf (sname [nst ++], 32, "%s", w [1]);
		}
	}
}

void stories_compile (Project *p) {
	char path [1100];
	Lines ls;
	FILE *f;
	Buf data = {0}, body [MAXS];
	int i, j, state = 0, cur = -1, offs [MAXS], dirs [3] = { -1, -1, -1 };
	Screen *cs = NULL;
	Fig *cf = NULL;
	int frow = 0;

	nst = nscr = nfig = 0;
	p->has_stories = 0;
	path_join (path, p->gfx, "stories.txt");
	F = path;
	if (!lines_read (&ls, path) || !ls.n) {
		path_join (path, p->build, "stories.h");
		f = fopen (path, "w");
		if (f) { fprintf (f, "/* Made by totete: no gfx/stories.txt, no stories. */\n"); fclose (f); }
		return;
	}
	free (scr);
	scr = calloc (MAXS, sizeof (Screen));
	memset (body, 0, sizeof body);
	names_pass (&ls);
	for (i = 0; i < ls.n; i ++) {
		char copy [1024], *w [72];
		int n;
		snprintf (copy, sizeof copy, "%s", ls.l [i]);
		n = split (copy, w, 72);
		L = i + 1;
		if (!n) continue;
		if (state == 1 && cf) {                     /* a figure's rows */
			if (!strcmp (w [0], "end")) {
				if (frow != cf->h) die (F, L, "figure %s: %d rows, not %d", cf->name, frow, cf->h);
				state = 0; cf = NULL; continue;
			}
			if (n != cf->w || frow >= cf->h) die (F, L, "figure %s: rows of %d cells TILE/ATTR", cf->name, cf->w);
			for (j = 0; j < n; j ++) {
				char *sl = strchr (w [j], '/');
				if (!sl) die (F, L, "a cell is TILE/ATTR");
				*sl = 0;
				cf->t [frow * cf->w + j] = word_num (w [j], 255, "tile");
				cf->a [frow * cf->w + j] = word_num (sl + 1, 255, "attr");
				keep_tile (p, cf->t [frow * cf->w + j]);
			}
			frow ++;
			continue;
		}
		if (state == 2) {                           /* a screen */
			if (!strcmp (w [0], "end")) { state = 0; cs = NULL; continue; }
			if (!strcmp (w [0], "png") && n == 2) screen_png (p, cs, w [1]);
			else if (!strcmp (w [0], "char") && n == 5) {
				int x = word_num (w [1], 31, "X"), y = word_num (w [2], 23, "Y");
				cs->tile [y][x] = word_num (w [3], 255, "tile"); cs->attr [y][x] = word_num (w [4], 255, "attr");
			} else if (!strcmp (w [0], "rect") && n == 7) {
				int x = word_num (w [1], 31, "X"), y = word_num (w [2], 23, "Y"), t = word_num (w [3], 255, "tile");
				int a = word_num (w [4], 255, "attr"), x2 = word_num (w [5], 31, "X2"), y2 = word_num (w [6], 23, "Y2"), xx, yy;
				for (yy = y; yy <= y2; yy ++) for (xx = x; xx <= x2; xx ++) { cs->tile [yy][xx] = t; cs->attr [yy][xx] = a; }
			} else if (!strcmp (w [0], "strip") && n >= 5) {
				int x = word_num (w [1], 31, "X"), y = word_num (w [2], 23, "Y"), a = word_num (w [3], 255, "attr");
				if (x + n - 4 > 32) die (F, L, "strip: past column 31");
				for (j = 4; j < n; j ++) { cs->tile [y][x + j - 4] = word_num (w [j], 255, "tile"); cs->attr [y][x + j - 4] = a; }
			} else if (!strcmp (w [0], "art") && n == 4) {
				Art *a = &p->art [art_load (p, w [1], F, L)];
				int x = word_num (w [2], 31, "X"), y = word_num (w [3], 23, "Y"), xx, yy;
				if (x + a->w > 32 || y + a->h > 24) die (F, L, "art %s (%dx%d cells): past the screen", a->name, a->w, a->h);
				for (yy = 0; yy < a->h; yy ++)
					for (xx = 0; xx < a->w; xx ++) {
						int v = a->cell [yy * 32 + xx];
						if (v < 0) continue;
						cs->tile [y + yy][x + xx] = 152 + (v & 15);
						cs->attr [y + yy][x + xx] = ((v >> 4) & 7) | ((v >> 7) & 7) << 3 | ((v >> 10) & 1) << 6;
					}
			} else die (F, L, "in a screen: char, rect, strip, png, art or end");
			continue;
		}
		if (state == 3) {                           /* a story */
			Buf *b = &body [cur];
			const char *c = w [0];
			if (!strcmp (c, "end")) { buf_add (b, 0); state = 0; continue; }
			if (!strcmp (c, "cls") && n == 1) buf_add (b, 1);
			else if ((!strcmp (c, "text") || !strcmp (c, "type")) && n == 5)
				add_text (b, c [1] == 'y' ? 3 : 2, word_num (w [1], 23, "row"), word_num (w [2], 31, "column"),
				          word_num (w [3], 255, "attr"), unquote (w [4]));
			else if ((!strcmp (c, "centre") || !strcmp (c, "ctype")) && n == 4) {
				const char *s = unquote (w [3]);
				int len = strlen (s);
				add_text (b, c [1] == 't' ? 3 : 2, word_num (w [1], 23, "row"), len >= 32 ? 0 : 16 - len / 2,
				          word_num (w [2], 255, "attr"), s);
			} else if (!strcmp (c, "wait") && n == 2) { buf_add (b, 5); buf_add (b, word_num (w [1], 255, "frames")); }
			else if (!strcmp (c, "key") && n == 1) buf_add (b, 6);
			else if (!strcmp (c, "sound") && n == 2) {
				int k = sfx_index (p, w [1]);
				if (k < 0) die (F, L, "no sound %s in sound/sfx.txt", w [1]);
				buf_add (b, 7); buf_add (b, k);
			} else if (!strcmp (c, "draw") && n == 2) {
				int k = screen_find (w [1]);
				if (k < 0) die (F, L, "no screen %s (screens go before the stories that draw them)", w [1]);
				scr [k].used = 1;
				buf_add (b, 0x13); buf_add (b, k); buf_add (b, 0);   /* (the offset, filled later) */
			} else if (!strcmp (c, "move") && n == 7) {
				int k = fig_find (w [1]), a0, r0, c0, r1, c1;
				Fig *g;
				if (k < 0) die (F, L, "no figure %s", w [1]);
				g = &fig [k];
				r0 = word_num (w [2], 23, "row"); c0 = word_num (w [3], 31, "column");
				r1 = word_num (w [4], 23, "row"); c1 = word_num (w [5], 31, "column");
				if (r0 != r1 && c0 != c1 && abs (r1 - r0) != abs (c1 - c0))
					die (F, L, "move: across, up or down, or a diagonal of 45 degrees");
				a0 = g->a [0];
				for (j = 1; j < g->w * g->h; j ++) if (g->a [j] != a0) a0 = 0;
				buf_add (b, 8); buf_add (b, r0); buf_add (b, c0); buf_add (b, r1); buf_add (b, c1);
				buf_add (b, word_num (w [6], 255, "delay")); buf_add (b, g->w); buf_add (b, g->h); buf_add (b, a0);
				buf_addn (b, g->t, g->w * g->h);
				if (!a0) buf_addn (b, g->a, g->w * g->h);
			} else if (!strcmp (c, "stars") && n == 2) { buf_add (b, 9); buf_add (b, word_num (w [1], 255, "how many")); }
			else if (!strcmp (c, "flash") && n == 5) {
				const char *s1, *s2;
				int r1 = word_num (w [1], 23, "row"), r2 = word_num (w [3], 23, "row"), n1, n2;
				s1 = unquote (w [2]); s2 = unquote (w [4]);
				n1 = strlen (s1); n2 = strlen (s2);
				if (n1 > 32 || n2 > 32) die (F, L, "flash: 32 letters a line at most");
				buf_add (b, 0x0A);
				buf_add (b, r1); buf_add (b, 16 - n1 / 2); buf_add (b, n1); buf_addn (b, (const unsigned char *) s1, n1);
				buf_add (b, r2); buf_add (b, 16 - n2 / 2); buf_add (b, n2); buf_addn (b, (const unsigned char *) s2, n2);
			} else if (!strcmp (c, "lives") && n == 4) {
				buf_add (b, 0x0B); buf_add (b, word_num (w [1], 23, "row")); buf_add (b, word_num (w [2], 31, "column"));
				buf_add (b, word_num (w [3], 255, "attr"));
			} else if (!strcmp (c, "bylives") && n >= 5) {
				buf_add (b, 0x0F); buf_add (b, word_num (w [1], 23, "row")); buf_add (b, word_num (w [2], 31, "column"));
				buf_add (b, word_num (w [3], 255, "attr")); buf_add (b, n - 4);
				for (j = 4; j < n; j ++) {
					const char *s = unquote (w [j]);
					buf_add (b, strlen (s)); buf_addn (b, (const unsigned char *) s, strlen (s));
				}
			} else if (!strcmp (c, "stripes") && n == 4) {
				buf_add (b, 0x0C); buf_add (b, word_num (w [1], 23, "step"));
				buf_add (b, word_num (w [2], 255, "tile")); buf_add (b, word_num (w [3], 255, "tile"));
				keep_tile (p, atoi (w [2])); keep_tile (p, atoi (w [3]));
			} else if (!strcmp (c, "hud") && n == 1) buf_add (b, 0x0D);
			else if (!strcmp (c, "border") && n == 2) { buf_add (b, 0x10); buf_add (b, word_num (w [1], 7, "colour")); }
			else if (!strcmp (c, "call") && n == 2) {
				int k = story_index (p, w [1]);
				if (k < 0) die (F, L, "no story %s", w [1]);
				if (k == cur) die (F, L, "a story can't call itself");
				buf_add (b, 0x11); buf_add (b, k);
			} else if (!strcmp (c, "flag") && n == 3) {
				char sp [1100];
				FILE *sf;
				path_join (sp, p->gfx, "script.txt");
				sf = fopen (sp, "r");
				if (!sf) die (F, L, "flag: there is no gfx/script.txt (no flags)");
				fclose (sf);
				buf_add (b, 0x12); buf_add (b, word_num (w [1], 31, "flag")); buf_add (b, word_num (w [2], 255, "value"));
			} else die (F, L, "\"%s\": not a step of a story (see the manual: Stories)", c);
			continue;
		}
		/* state 0 */
		if (!strcmp (w [0], "story") && n == 2) {
			cur = story_index (p, w [1]);
			state = 3;
		} else if (!strcmp (w [0], "screen") && n == 2) {
			if (screen_find (w [1]) >= 0) die (F, L, "a second screen %s", w [1]);
			if (nscr == MAXS) die (F, L, "%d screens at most", MAXS);
			cs = &scr [nscr ++];
			memset (cs, 0, sizeof *cs);
			snprintf (cs->name, sizeof cs->name, "%s", w [1]);
			for (j = 0; j < 24 * 32; j ++) cs->tile [j / 32][j % 32] = 0x8000;
			cs->line = L;
			state = 2;
		} else if (!strcmp (w [0], "figure") && (n == 4 || n == 8)) {
			if (fig_find (w [1]) >= 0) die (F, L, "a second figure %s", w [1]);
			if (nfig == MAXS) die (F, L, "%d figures at most", MAXS);
			cf = &fig [nfig ++];
			snprintf (cf->name, sizeof cf->name, "%s", w [1]);
			if (n == 4) {
				cf->w = word_num (w [2], 32, "W"); cf->h = word_num (w [3], 24, "H");
				if (!cf->w || !cf->h || cf->w * cf->h > 64) die (F, L, "a figure: W x H, 64 cells at most");
				frow = 0; state = 1;
			} else {
				int k, x0, y0, x, y;
				if (strcmp (w [2], "from")) die (F, L, "figure NAME W H, or figure NAME from SCREEN X Y W H");
				k = screen_find (w [3]);
				if (k < 0) die (F, L, "no screen %s", w [3]);
				x0 = word_num (w [4], 31, "X"); y0 = word_num (w [5], 23, "Y");
				cf->w = word_num (w [6], 32, "W"); cf->h = word_num (w [7], 24, "H");
				if (!cf->w || !cf->h || cf->w * cf->h > 64) die (F, L, "a figure: 64 cells at most");
				for (y = 0; y < cf->h; y ++)
					for (x = 0; x < cf->w; x ++) {
						Screen *s = &scr [k];
						int t = (y0 + y < 24 && x0 + x < 32) ? s->tile [y0 + y][x0 + x] : 0x8000;
						cf->t [y * cf->w + x] = (t & 0x8000) ? 0 : t;
						cf->a [y * cf->w + x] = (t & 0x8000) ? 0x07 : s->attr [y0 + y][x0 + x];
					}
				cf = NULL;
			}
		} else if ((!strcmp (w [0], "title") || !strcmp (w [0], "won") || !strcmp (w [0], "over")) && n == 2) {
			int k = story_index (p, w [1]);
			if (k < 0) die (F, L, "no story %s", w [1]);
			dirs [w [0][0] == 't' ? 0 : w [0][0] == 'w' ? 1 : 2] = k;
		} else die (F, L, "story, screen, figure, title, won or over");
	}
	if (state) die (F, ls.n, "an \"end\" is missing");

	/* the data: the stories, then the screens; draw ops point at them */
	for (i = 0; i < nst; i ++) {
		if (!body [i].n) die (F, 0, "story %s has nothing in it", sname [i]);
		offs [i] = data.n;
		buf_addn (&data, body [i].b, body [i].n);
	}
	{       /* block art in the screens: where it is smaller, if it pays for
		   the decoder (or the rooms have it in anyway) */
		int gain = 0, use;
		char blk [MAXS];
		for (i = 0; i < nscr; i ++) {
			Buf a = {0}, c = {0};
			blk [i] = 0;
			if (!scr [i].used || p->cpc || !art_engine (p)) continue;
			screen_ops (&scr [i], &a);
			screen_ops_blk (&scr [i], &c);
			if (c.n < a.n) { blk [i] = 1; gain += a.n - c.n; }
			free (a.b); free (c.b);
		}
		use = gain && (p->art_used || gain > BLK_DECODER);
		for (i = 0; i < nscr; i ++) {
			int x, y;
			if (!scr [i].used) continue;
			scr [i].off = data.n;
			for (y = 0; y < 24; y ++) for (x = 0; x < 32; x ++)
				if (!(scr [i].tile [y][x] & 0x8000)) keep_tile (p, scr [i].tile [y][x]);
			if (use && blk [i]) screen_ops_blk (&scr [i], &data);
			else screen_ops (&scr [i], &data);
		}
		if (use) {
			p->art_used = 1;
			info ("stories: block art saves %d bytes", gain);
		}
	}
	/* fill the draw offsets: walk the ops of each story */
	for (i = 0; i < nst; i ++) {
		int k = offs [i];
		while (data.b [k]) {
			int op = data.b [k];
			if (op == 0x13) {
				int o = scr [data.b [k + 1]].off;
				data.b [k + 1] = o & 255; data.b [k + 2] = o >> 8;
				k += 3;
			} else if (op == 2 || op == 3) k += 5 + data.b [k + 4];
			else if (op == 1 || op == 6 || op == 0x0D) k += 1;
			else if (op == 5 || op == 7 || op == 9 || op == 0x10 || op == 0x11) k += 2;
			else if (op == 0x12) k += 3;
			else if (op == 0x0B || op == 0x0C) k += 4;
			else if (op == 8) {
				int wh = data.b [k + 6] * data.b [k + 7];
				k += 9 + wh + (data.b [k + 8] ? 0 : wh);
			} else if (op == 0x0A) {
				k += 3; k += 1 + data.b [k];
				k += 2; k += 1 + data.b [k];
			} else if (op == 0x0F) {
				int m = data.b [k + 4], q;
				k += 5;
				for (q = 0; q < m; q ++) k += 1 + data.b [k];
			} else die (F, 0, "stc: op %d (a bug)", op);
		}
	}
	p->has_stories = 1;
	path_join (path, p->build, "stories.h");
	f = fopen (path, "w");
	if (!f) die (path, 0, "can't write it");
	fprintf (f, "/* Made by totete from gfx/stories.txt. Do not edit. */\n#define USE_STORIES\n");
	if (dirs [0] >= 0) fprintf (f, "#define STORY_TITLE %d\n", dirs [0]);
	if (dirs [1] >= 0) fprintf (f, "#define STORY_WON %d\n", dirs [1]);
	if (dirs [2] >= 0) fprintf (f, "#define STORY_OVER %d\n", dirs [2]);
	for (i = 0; i < nst; i ++) {
		char up [40];
		for (j = 0; sname [i][j] && j < 39; j ++) up [j] = toupper ((unsigned char) sname [i][j]);
		up [j] = 0;
		fprintf (f, "#define ST_%s %d\n", up, i);
	}
	fprintf (f, "unsigned char stories [] = {");
	for (i = 0; i < data.n; i ++) fprintf (f, "%s%d", i ? (i % 24 ? ", " : ",\n\t") : "\n\t", data.b [i]);
	fprintf (f, "\n};\nunsigned int story_off [] = {");
	for (i = 0; i < nst; i ++) fprintf (f, "%s%d", i ? ", " : " ", offs [i]);
	fprintf (f, " };\n");
	fclose (f);
	info ("%d stories, %d screens, %d figures: %d bytes", nst, nscr, nfig, data.n);
	free (data.b);
	for (i = 0; i < MAXS; i ++) free (body [i].b);
}
