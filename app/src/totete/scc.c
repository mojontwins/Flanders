/*
 * TOTETE tools - scc.c
 * The script compiler: gfx/script.txt into bytecode for the engine's
 * interpreter (engine/script.h).
 *
 * Sections:   ENTERING GAME | ENTERING ANY | ENTERING SCREEN n |
 *             PRESS FIRE AT ANY | PRESS FIRE AT n | PLAYER HIT |
 *             ON EVERY FRAME | SUB name             ... END
 *             (n: a room number, or its name in map.txt)
 * Clauses:    IF condition (one per line) ... THEN action ... END
 * Aliases:    ALIAS %NAME = n   (%NAME is flag n, &%NAME the number n)
 *
 * Operands, one byte each step: 0-254 a number; FF x = the flag numbered
 * by operand x (FF 04 = $4, FF FF 04 = $$4); FF 80..88 = an engine
 * variable: NPANT PX PY LIFE EN_T EN_X EN_Y HDR1 RAIN. PANT is NPANT; a
 * room's name (map.txt) is its number: IF PANT = start; a behaviour's name
 * its id: IF EN_T = item. FF FE x = SLOT x, items [x] (the inventory:
 * ITEMS slots, 0 = EMPTY); x an operand too (SLOT $10).
 *
 * Conditions: 01 A B  A = B      02 A B  A < B     03 A B  A >= B
 *             04 A B  A <> B     21 A B  PLAYER IN_X (A, B)
 *             22 A B  PLAYER IN_Y (A, B)   23 X Y  PLAYER AT (X, Y)
 *             24 PLAYER FALLING  25 PLAYER NOT_FALLING  26 PLAYER STILL
 *             27 X Y  BLOCK AT (X, Y): a push block's top left
 *             28 X  PLAYER HAS X   29 X  PLAYER HASNT X
 *             2A SLOTS FREE      2B NOT SLOTS FREE
 *             2C F N  BIT F, N: bit N (0-7) of F is 1
 *             F0 TRUE            (> and <= swap the operands)
 * Actions:    00 P V  P = V      01 P V  P += V    02 P V  P -= V
 *             20 obj  DRAW (a roomed object, compact)
 *             30 X  ADD ITEM X (into the first EMPTY slot, if any)
 *             31 X  REMOVE ITEM X (its first slot, if any)
 *             33 FF P N  SET P, N (bit N of P to 1)   34 FF P N  RESET P, N
 *             32 X Y N ATTR  DRAW ITEM X, Y, N[, ATTR]: item N's 2 x 2
 *                tiles (ITEM_CHAR + (N - 1) x 4; 0: tile 0) as a room tile
 *             6D N X Y  WARP TO N, X, Y           E0 N  SOUND N (or NAME)
 *             E1 SHOW            E3 X Y ATTR LO HI  TEXT X, Y[, ATTR], "..."
 *             E4 N  PAUSE N      E5 N  EXTERN N: do_extern_action (N)
 *             E6 RESPAWN (PLAYER HIT: the baddie that touched, again)
 *             E7 N  STORY N: a story of gfx/stories.txt (stc.c)
 *             F5 DIE             F0 WIN GAME       F1 GAME OVER
 *             F2 BREAK           F3 OVERRIDE HIT   F4 LO HI  CALL name
 *
 * A clause: its length (the bytes after it), conditions, FF, actions, FF.
 * A section: clauses, then 00. script_index: id, offset (2 bytes), ...,
 * FF; ids 0 entering game, 1 entering any, 2 fire at any, 3 player hit,
 * 4 on every frame, 5 + 2n entering screen n, 6 + 2n fire at n.
 */
#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAXTOK 32

static const char *SF;                  /* the file, for errors */
static int SL;                          /* the line */

static char *tok [MAXTOK];
static int ntok, ti;

/* the tokens of a line: words ($4, %A, NPANT, 12), operators, "strings";
   commas and parentheses are separators */
static void lex (char *s) {
	static char store [2048];
	char *o = store;
	ntok = 0; ti = 0;
	while (*s && ntok < MAXTOK) {
		if (*s == ' ' || *s == '\t' || *s == ',' || *s == '(' || *s == ')') { s ++; continue; }
		if (*s == '#' || (s [0] == '/' && s [1] == '/')) break;
		tok [ntok ++] = o;
		if (*s == '"') {
			*o ++ = *s ++;
			while (*s && *s != '"') *o ++ = *s ++;
			if (*s != '"') die (SF, SL, "a string without its closing quote");
			*o ++ = *s ++;
		} else if (strchr ("=<>!+-", *s)) {
			*o ++ = *s ++;
			if (*s == '=' || (o [-1] == '<' && *s == '>')) *o ++ = *s ++;
		} else {
			while (*s && !strchr (" \t,()=<>!+-#\"", *s)) *o ++ = *s ++;
		}
		*o ++ = 0;
	}
}

static int is (const char *a) {
	return ti < ntok && !strcasecmp (tok [ti], a);
}

static char *next (const char *what) {
	if (ti >= ntok) die (SF, SL, "%s missing", what);
	return tok [ti ++];
}

static void want (const char *a) {
	if (!is (a)) die (SF, SL, "%s expected", a);
	ti ++;
}

/* aliases */
static char al_name [128][32];
static int al_flag [128], nal;

static int alias (const char *name) {
	int i;
	for (i = 0; i < nal; i ++) if (!strcasecmp (al_name [i], name)) return al_flag [i];
	die (SF, SL, "no alias %s", name);
	return 0;
}

static const char *EVARS [] = { "NPANT", "PX", "PY", "LIFE", "EN_T", "EN_X", "EN_Y", "HDR1", "RAIN", "EN_I", 0 };

static Project *SP;                     /* the project, for rooms by name */

static void operand (Buf *b);

/* the inventory: the script needs ITEMS slots */
static void need_items (void) {
	if (config_int (&SP->cfg, "ITEMS", 0) < 1)
		die (SF, SL, "the inventory (SLOT, PLAYER HAS, ADD ITEM...) needs ITEMS, its slots (1-8), in config.h");
}

/* an item number written as a number: its tiles go in the game */
static void item_seen (Buf *b, int at) {   /* at: where the operand starts */
	if (b->n == at + 1 && b->b [at] > SP->item_max) SP->item_max = b->b [at];
}

/* an operand from the word s into b */
static void operand_s (Buf *b, const char *s) {
	int i, n;
	if (!strcasecmp (s, "PANT")) s = "NPANT";
	if (!strcasecmp (s, "SLOT")) { need_items (); buf_add (b, 0xFF); buf_add (b, 0xFE); operand (b); return; }
	if (*s == '$' && isdigit ((unsigned char) s [1]) && num (s + 1, 254) >= 128) die (SF, SL, "%s: flags are $0 to $127", s);
	if (*s == '$') { buf_add (b, 0xFF); operand_s (b, s + 1); return; }
	if (*s == '%') { buf_add (b, 0xFF); buf_add (b, alias (s)); return; }
	if (*s == '&') {
		if (s [1] != '%') die (SF, SL, "& goes before an alias: &%%NAME");
		buf_add (b, alias (s + 1));
		return;
	}
	if (!strcasecmp (s, "EN_I")) SP->en_i = 1;      /* (a hit sets it) */
	for (i = 0; EVARS [i]; i ++)
		if (!strcasecmp (s, EVARS [i])) { buf_add (b, 0xFF); buf_add (b, 0x80 + i); return; }
	n = num (s, 254);
	if (n < 0 && SP && (isalpha ((unsigned char) *s) || *s == '_'))     /* a room by its name */
		for (i = 0; i < SP->nmap; i ++) if (!strcmp (SP->map [i].name, s)) { n = i; break; }
	if (n < 0 && !strcasecmp (s, "OFF")) n = 0;     /* EN_T = OFF: no behaviour */
	if (n < 0 && SP)                    /* a behaviour by its name: its id (IF EN_T = item) */
		for (i = 0; i < SP->nbeh; i ++) if (!strcmp (SP->beh [i].name, s)) { n = SP->beh [i].id; break; }
	if (n < 0) die (SF, SL, "%s: not a number 0-254, a room of map.txt, a behaviour, a flag ($n, %%ALIAS) or an engine variable", s);
	buf_add (b, n);
}

static void operand (Buf *b) {
	operand_s (b, next ("a value"));
}

/* a place to write: a flag or an engine variable */
static void place (Buf *b) {
	char *s = next ("a flag or an engine variable");
	int i;
	if (*s != '$' && *s != '%' && strcasecmp (s, "PANT") && strcasecmp (s, "SLOT")) {
		for (i = 0; EVARS [i]; i ++) if (!strcasecmp (s, EVARS [i])) break;
		if (!EVARS [i]) die (SF, SL, "%s: can't be written (a flag $n, %%ALIAS or an engine variable)", s);
	}
	operand_s (b, s);
	if (!strcasecmp (s, "EN_T") || !strcasecmp (s, "EN_I")) SP->en_write = SP->en_i = 1;   /* (the engine: the baddie's record too) */
}

static int raw (int max) {
	char *s = next ("a number");
	int n = num (s, max);
	if (n < 0) die (SF, SL, "%s: a number 0-%d", s, max);
	return n;
}

/* a map room: a number, or its name */
static int room_ref (Project *p) {
	char *s = next ("a room");
	int i, n = num (s, 255);
	if (n >= 0) {
		if (n >= p->nmap) die (SF, SL, "room %d: map.txt has %d", n, p->nmap);
		return n;
	}
	for (i = 0; i < p->nmap; i ++) if (!strcmp (p->map [i].name, s)) return i;
	die (SF, SL, "room %s is not in map.txt", s);
	return 0;
}

/* subroutines: offsets in script_data, and the CALLs waiting for them */
static char sub_name [64][32];
static int sub_off [64], nsub;
static char fix_name [256][32];
static int fix_at [256], nfix;

static int text_add (Project *p, const char *s) {
	Buf *t = &p->sc_texts;
	int i, n = (int) strlen (s);
	for (i = 0; i + n < t->n; i ++)
		if (!memcmp (t->b + i, s, n) && t->b [i + n] == 0 && (i == 0 || t->b [i - 1] == 0)) return i;
	i = t->n;
	buf_addn (t, (const unsigned char *) s, n);
	buf_add (t, 0);
	return i;
}

static int condition (Project *p, Buf *b) {
	int op = 0;
	(void) p;
	if (is ("TRUE")) { ti ++; buf_add (b, 0xF0); return 0xF0; }
	if (is ("PLAYER")) {
		ti ++;
		if (is ("IN_X")) { ti ++; buf_add (b, 0x21); operand (b); operand (b); return 0x21; }
		if (is ("IN_Y")) { ti ++; buf_add (b, 0x22); operand (b); operand (b); return 0x22; }
		if (is ("AT")) { ti ++; buf_add (b, 0x23); operand (b); operand (b); return 0x23; }
		if (is ("FALLING")) { ti ++; buf_add (b, 0x24); return 0x24; }
		if (is ("NOT_FALLING")) { ti ++; buf_add (b, 0x25); return 0x25; }
		if (is ("STILL")) { ti ++; buf_add (b, 0x26); return 0x26; }
		if (is ("HAS") || is ("HASNT")) {
			int c = is ("HAS") ? 0x28 : 0x29;
			need_items ();
			int at;
			ti ++; buf_add (b, c); at = b->n; operand (b); item_seen (b, at); return c;
		}
		die (SF, SL, "PLAYER IN_X, IN_Y, AT, FALLING, NOT_FALLING, STILL, HAS or HASNT");
	}
	if (is ("BIT")) {                   /* BIT F, N */
		ti ++; buf_add (b, 0x2C);
		operand (b); operand (b);
		return 0x2C;
	}
	if (is ("SLOTS") || (is ("NOT") && ti + 1 < ntok && !strcasecmp (tok [ti + 1], "SLOTS"))) {
		int c = is ("NOT") ? 0x2B : 0x2A;
		need_items ();
		ti += c == 0x2B ? 2 : 1; want ("FREE");
		buf_add (b, c); return c;
	}
	if (is ("BLOCK")) {
		ti ++; want ("AT");
		if (!p->push_tile) die (SF, SL, "BLOCK AT: gfx/tiles.txt has no push block");
		buf_add (b, 0x27); operand (b); operand (b); return 0x27;
	}
	{
		Buf A = {0}, C = {0};
		char *o;
		int swap = 0;
		operand (&A);                   /* (SLOT n: two words) */
		o = next ("a comparison");
		operand (&C);
		if (!strcmp (o, "=")) op = 1;
		else if (!strcmp (o, "<")) op = 2;
		else if (!strcmp (o, ">=")) op = 3;
		else if (!strcmp (o, "<>") || !strcmp (o, "!=")) op = 4;
		else if (!strcmp (o, ">")) { op = 2; swap = 1; }
		else if (!strcmp (o, "<=")) { op = 3; swap = 1; }
		else die (SF, SL, "%s: = < > >= <= <>", o);
		buf_add (b, op);
		buf_addn (b, swap ? C.b : A.b, swap ? C.n : A.n);
		buf_addn (b, swap ? A.b : C.b, swap ? A.n : C.n);
		free (A.b); free (C.b);
		return op;
	}
}

static int action (Project *p, Buf *b, int clause_start) {
	if (is ("DRAW") && ti + 1 < ntok && !strcasecmp (tok [ti + 1], "ITEM")) {
		int at, a = config_int (&p->cfg, "ITEM_ATTR", 0x47) & 0x3F;    /* (not solid, not deadly) */
		ti += 2;
		buf_add (b, 0x32);
		operand (b); operand (b);
		at = b->n; operand (b); item_seen (b, at);
		if (ti < ntok) a = raw (255);
		buf_add (b, a);
		return 0x32;
	}
	if (is ("DRAW")) {
		unsigned char tiles [256];
		int t, n;
		memset (tiles, 0, 256);
		ti ++;
		buf_add (b, 0x20);
		n = obj_encode (p, tok + ti, ntok - ti, b, tiles, SF, SL);
		if (!n) die (SF, SL, "DRAW char|rect|pattern|zigzag ... (a roomed object)");
		ti += n;
		for (t = 0; t < 256; t ++) if (tiles [t]) p->tile_used [t] = 1;
		return 0x20;
	}
	if (is ("WARP")) {
		ti ++; want ("TO");
		buf_add (b, 0x6D); buf_add (b, room_ref (p)); operand (b); operand (b);
		return 0x6D;
	}
	if (is ("SOUND")) {
		int k;
		ti ++;
		buf_add (b, 0xE0);
		if (ti < ntok && (k = sfx_index (p, tok [ti])) >= 0) { ti ++; buf_add (b, k); }
		else operand (b);
		return 0xE0;
	}
	if (is ("SHOW")) { ti ++; buf_add (b, 0xE1); return 0xE1; }
	if (is ("PAUSE")) { ti ++; buf_add (b, 0xE4); operand (b); return 0xE4; }
	if (is ("TEXT")) {
		int x, y, a, off;
		char *s, str [256];
		size_t i, n;
		ti ++;
		x = raw (31); y = raw (23);
		a = config_int (&p->cfg, "TEXT_ATTR", 0x47);
		if (ti < ntok && tok [ti][0] != '"') a = raw (255);
		s = next ("the text");
		if (s [0] != '"') die (SF, SL, "TEXT X, Y[, ATTR], \"TEXT\"");
		n = strlen (s) - 2;
		if (n > 250) die (SF, SL, "text too long");
		for (i = 0; i < n; i ++) {
			int c = toupper ((unsigned char) s [i + 1]);
			if (c != '|' && (c < 32 || c > 95)) die (SF, SL, "TEXT: characters 32-95 and | only");
			str [i] = (char) c;
		}
		str [n] = 0;
		off = text_add (p, str);
		buf_add (b, 0xE3); buf_add (b, x); buf_add (b, y); buf_add (b, a);
		buf_add (b, off & 255); buf_add (b, off >> 8);
		return 0xE3;
	}
	if (is ("EXTERN")) {
		char path [1100];
		ti ++;
		path_join (path, p->dir, "extern.h");
		{ FILE *ef = fopen (path, "r"); if (ef) fclose (ef); else die (SF, SL, "EXTERN n calls do_extern_action (n) in extern.h, and the game has no extern.h"); }
		buf_add (b, 0xE5); operand (b); return 0xE5;
	}
	if (is ("RESPAWN")) { ti ++; buf_add (b, 0xE6); return 0xE6; }
	if (is ("SET") || is ("RESET")) {   /* SET P, N / RESET P, N: one bit */
		int c = is ("SET") ? 0x33 : 0x34;
		ti ++; buf_add (b, c);
		place (b); operand (b);
		return c;
	}
	if (is ("ADD") || is ("REMOVE")) {
		int c = is ("ADD") ? 0x30 : 0x31, at;
		need_items ();
		ti ++; want ("ITEM");
		buf_add (b, c); at = b->n; operand (b); item_seen (b, at);
		return c;
	}
	if (is ("STORY")) {
		int k;
		ti ++;
		if (ti >= ntok) die (SF, SL, "STORY NAME (a story of gfx/stories.txt)");
		k = story_index (p, tok [ti]);
		if (k < 0) die (SF, SL, "no story %s in gfx/stories.txt", tok [ti]);
		ti ++;
		buf_add (b, 0xE7); buf_add (b, k); return 0xE7;
	}
	if (is ("DIE")) { ti ++; buf_add (b, 0xF5); return 0xF5; }
	if (is ("WIN")) { ti ++; want ("GAME"); buf_add (b, 0xF0); return 0xF0; }
	if (is ("GAME")) { ti ++; want ("OVER"); buf_add (b, 0xF1); return 0xF1; }
	if (is ("BREAK")) { ti ++; buf_add (b, 0xF2); return 0xF2; }
	if (is ("OVERRIDE")) { ti ++; want ("HIT"); buf_add (b, 0xF3); return 0xF3; }
	if (is ("CALL")) {
		char *s;
		ti ++;
		s = next ("a subroutine");
		if (nfix == 256) die (SF, SL, "too many CALLs");
		buf_add (b, 0xF4);
		snprintf (fix_name [nfix], 32, "%s", s);
		fix_at [nfix ++] = - (b->n - clause_start) - 1;   /* relative for now */
		buf_add (b, 0); buf_add (b, 0);
		return 0xF4;
	}
	{
		Buf pl = {0};
		char *o;
		int op = 0;
		place (&pl);
		o = next ("=, += or -=");
		if (!strcmp (o, "=")) op = 0;
		else if (!strcmp (o, "+=")) op = 1;
		else if (!strcmp (o, "-=")) op = 2;
		else die (SF, SL, "unknown action (%s)", o);
		buf_add (b, op);
		buf_addn (b, pl.b, pl.n);
		{
			int at = b->n;
			operand (b);
			if (pl.n >= 2 && pl.b [1] == 0xFE) item_seen (b, at);    /* SLOT n = ITEM */
		}
		free (pl.b);
		return op;
	}
}

void script_compile (Project *p) {
	char path [1100];
	Lines ls;
	int i, j, state = 0, sec_id = -1, ids [512], nid = 0, ifix0 = 0;
	Buf clause = {0};
	int clause_fix0 = 0;

	path_join (path, p->gfx, "script.txt");
	SF = path;
	if (!lines_read (&ls, path)) return;
	nal = nsub = nfix = 0;
	SP = p;
	for (i = 0; i < ls.n; i ++) {
		char copy [1024];
		snprintf (copy, sizeof copy, "%s", ls.l [i]);
		SL = i + 1;
		lex (copy);
		if (!ntok) continue;
		if (state == 0) {
			int id = -1, kind = -1;
			if (is ("ALIAS")) {
				char *n;
				ti ++;
				n = next ("%NAME");
				if (n [0] != '%') die (SF, SL, "ALIAS %%NAME = n");
				want ("=");
				if (nal == 128) die (SF, SL, "too many aliases");
				snprintf (al_name [nal], 32, "%s", n);
				al_flag [nal] = raw (31);
				nal ++;
				continue;
			}
			if (is ("ENTERING")) {
				ti ++;
				if (is ("GAME")) { id = 0; kind = 0; }
				else if (is ("ANY")) { id = 1; kind = 1; }
				else if (is ("SCREEN")) { ti ++; id = 5 + 2 * room_ref (p); kind = 5; ti --; }
				else die (SF, SL, "ENTERING GAME, ANY or SCREEN n");
				ti ++;
			} else if (is ("PRESS")) {
				ti ++; want ("FIRE"); want ("AT");
				if (is ("ANY")) { id = 2; kind = 2; ti ++; }
				else { id = 6 + 2 * room_ref (p); kind = 6; }
			} else if (is ("PLAYER")) {
				ti ++; want ("HIT"); id = 3; kind = 3;
			} else if (is ("ON")) {
				ti ++; want ("EVERY"); want ("FRAME"); id = 4; kind = 4;
			} else if (is ("SUB")) {
				char *n;
				ti ++;
				n = next ("its name");
				for (j = 0; j < nsub; j ++) if (!strcmp (sub_name [j], n)) die (SF, SL, "SUB %s twice", n);
				if (nsub == 64) die (SF, SL, "too many subroutines");
				snprintf (sub_name [nsub], 32, "%s", n);
				sub_off [nsub ++] = p->sc_data.n;
				kind = 7; id = -1;
			} else die (SF, SL, "a section expected (ENTERING ..., PRESS FIRE AT ..., PLAYER HIT, ON EVERY FRAME, SUB, ALIAS)");
			if (ti != ntok) die (SF, SL, "%s: unexpected", tok [ti]);
			if (id >= 255) die (SF, SL, "room number too high for a section");
			if (id >= 0) {
				for (j = 0; j < nid; j ++) if (ids [j] == id) die (SF, SL, "this section twice");
				ids [nid ++] = id;
				buf_add (&p->sc_index, id);
				buf_add (&p->sc_index, p->sc_data.n & 255);
				buf_add (&p->sc_index, p->sc_data.n >> 8);
			}
			p->has_s [kind] = 1;
			sec_id = id;
			state = 1;
			continue;
		}
		if (state == 1) {
			if (is ("END")) { buf_add (&p->sc_data, 0); state = 0; continue; }
			if (!is ("IF")) die (SF, SL, "IF or END expected");
			clause.n = 0;
			clause_fix0 = nfix;
			state = 2;
		}
		if (state == 2) {
			if (is ("THEN")) {
				ti ++;
				if (ti != ntok) die (SF, SL, "THEN on its own line");
				buf_add (&clause, 0xFF);
				state = 3;
				continue;
			}
			want ("IF");
			p->use_c [condition (p, &clause)] = 1;
			if (ti != ntok) die (SF, SL, "%s: one condition per IF", tok [ti]);
			continue;
		}
		if (state == 3) {
			if (is ("END")) {
				int k;
				buf_add (&clause, 0xFF);
				if (clause.n > 255) die (SF, SL, "a clause longer than 255 bytes: split it");
				buf_add (&p->sc_data, clause.n);
				for (k = clause_fix0; k < nfix; k ++) fix_at [k] = p->sc_data.n + (- fix_at [k] - 1);
				buf_addn (&p->sc_data, clause.b, clause.n);
				state = 1;
				continue;
			}
			p->use_a [action (p, &clause, 0)] = 1;
			if (ti != ntok) die (SF, SL, "%s: one action per line", tok [ti]);
			continue;
		}
	}
	(void) sec_id; (void) ifix0;
	if (state) die (SF, 0, "the file ends inside a section (END missing)");
	buf_add (&p->sc_index, 0xFF);
	for (i = 0; i < nfix; i ++) {
		for (j = 0; j < nsub; j ++) if (!strcmp (sub_name [j], fix_name [i])) break;
		if (j == nsub) die (SF, 0, "CALL %s: no such SUB", fix_name [i]);
		p->sc_data.b [fix_at [i]] = sub_off [j] & 255;
		p->sc_data.b [fix_at [i] + 1] = sub_off [j] >> 8;
	}
	if (!p->sc_data.n) buf_add (&p->sc_data, 0);
	p->has_script = 1;
}
