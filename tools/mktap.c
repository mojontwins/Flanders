/*
 * TOTETE tools - mktap.c
 * build/game.tap: a BASIC loader, the loading screen (gfx/loading.scr, if
 * there is one: 6912 bytes) and the code (build/game.bin at 24200).
 *   10 BORDER 0: PAPER 0: INK 0: CLEAR 24199: LOAD ""SCREEN$:
 *      POKE VAL "23739",CODE "o": LOAD ""CODE: RANDOMIZE USR 24200
 * The POKE stops "Bytes: name" printing over the loading screen.
 */
#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define ORG 24200

static void block (Buf *o, int flag, const unsigned char *d, int n) {
	int i, x = flag;
	buf_add (o, (n + 2) & 255); buf_add (o, (n + 2) >> 8);
	buf_add (o, flag);
	for (i = 0; i < n; i ++) { buf_add (o, d [i]); x ^= d [i]; }
	buf_add (o, x);
}

static void header (Buf *o, int kind, const char *name, int len, int p1, int p2) {
	unsigned char h [17];
	int i;
	h [0] = kind;
	for (i = 0; i < 10; i ++) h [1 + i] = (i < (int) strlen (name)) ? name [i] : ' ';
	h [11] = len & 255; h [12] = len >> 8;
	h [13] = p1 & 255; h [14] = p1 >> 8;
	h [15] = p2 & 255; h [16] = p2 >> 8;
	block (o, 0, h, 17);
}

static void bnum (Buf *b, int n) {
	char s [8];
	int i;
	sprintf (s, "%d", n);
	for (i = 0; s [i]; i ++) buf_add (b, s [i]);
	buf_add (b, 0x0E); buf_add (b, 0); buf_add (b, 0);
	buf_add (b, n & 255); buf_add (b, n >> 8); buf_add (b, 0);
}

static unsigned char *slurp (const char *path, int *n) {
	FILE *f = fopen (path, "rb");
	unsigned char *d;
	if (!f) return 0;
	fseek (f, 0, SEEK_END);
	*n = (int) ftell (f);
	fseek (f, 0, SEEK_SET);
	d = malloc (*n);
	if (fread (d, 1, *n, f) != (size_t) *n) die (path, 0, "can't read it");
	fclose (f);
	return d;
}

static void bstr (Buf *b, const char *s) {
	for (; *s; s ++) buf_add (b, *s);
}

void mktap_run (Project *p) {
	char path [1100], name [11];
	Buf line = {0}, prog = {0}, out = {0};
	unsigned char *code, *scr;
	int ncode, nscr = 0, i;
	const char *gn = config_str (&p->cfg, "GAME_NAME", "\"GAME\"");
	FILE *f;

	path_join (path, p->build, "game.bin");
	code = slurp (path, &ncode);
	if (!code) die (path, 0, "missing (compile first)");
	path_join (path, p->gfx, "loading.scr");
	scr = slurp (path, &nscr);
	if (scr && nscr != 6912) die (path, 0, "must be 6912 bytes");

	/* the name on the tape: GAME_NAME, 10 characters */
	for (i = 0; i < 10 && gn [i + 1] && gn [i + 1] != '"'; i ++) name [i] = toupper ((unsigned char) gn [i + 1]);
	name [i] = 0;

	buf_add (&line, 0xE7); bnum (&line, 0); buf_add (&line, ':');      /* BORDER 0 */
	buf_add (&line, 0xDA); bnum (&line, 0); buf_add (&line, ':');      /* PAPER 0 */
	buf_add (&line, 0xD9); bnum (&line, 0); buf_add (&line, ':');      /* INK 0 */
	buf_add (&line, 0xFD); bnum (&line, ORG - 1); buf_add (&line, ':'); /* CLEAR */
	if (scr) {
		buf_add (&line, 0xEF); bstr (&line, "\"\""); buf_add (&line, 0xAA); buf_add (&line, ':');
		buf_add (&line, 0xF4); buf_add (&line, 0xB0); bstr (&line, "\"23739\",");
		buf_add (&line, 0xAF); bstr (&line, "\"o\":");
	}
	buf_add (&line, 0xEF); bstr (&line, "\"\""); buf_add (&line, 0xAF); buf_add (&line, ':');
	buf_add (&line, 0xF9); buf_add (&line, 0xC0); bnum (&line, ORG); buf_add (&line, 0x0D);
	buf_add (&prog, 0); buf_add (&prog, 10);
	buf_add (&prog, line.n & 255); buf_add (&prog, line.n >> 8);
	buf_addn (&prog, line.b, line.n);

	header (&out, 0, name, prog.n, 10, prog.n);
	block (&out, 255, prog.b, prog.n);
	if (scr) {
		header (&out, 3, "screen", 6912, 16384, 32768);
		block (&out, 255, scr, 6912);
	}
	header (&out, 3, "code", ncode, ORG, 32768);
	block (&out, 255, code, ncode);
	path_join (path, p->build, "game.tap");
	f = fopen (path, "wb");
	if (!f) die (path, 0, "can't write it");
	fwrite (out.b, 1, out.n, f);
	fclose (f);
	printf ("totete: %s, %d bytes of code%s\n", path, ncode, scr ? ", with the loading screen" : "");
}
