/*
 * TOTETE tools - wyz.c
 * A WYZ Tracker 2.0 song (.wyz) to what the CPC's WYZ player 0.47c plays:
 * the .mus (the tracker's "Export": SongBinProvider.GenerateSong) and its
 * instruments and rhythm effects (GenerateInstrumentsAndFX), these as
 * z80asm source for the engine. A plain C rewrite of the Mojon Twins'
 * wyz2mus (fmt=cpc), itself from the tracker's sources
 * (https://github.com/AugustoRuiz/WYZTracker).
 *
 * The .wyz is the tracker's Song saved by .NET's XmlSerializer, gzipped
 * (or not, in some old ones). gzip's deflate is undone with stb_image's
 * inflate (it is in the program already for the PNGs).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include "project.h"

/* stb_image (conv.c) */
char *stbi_zlib_decode_noheader_malloc (const char *buffer, int len, int *outlen);

#define NADA (-999999)                  /* what .NET writes as int.MinValue */

/* ====================================================================== */
/* XML: just what XmlSerializer writes                                     */
/* ====================================================================== */

typedef struct {
	char *nm, *tx;
	int first, last, next, nil;
} XNode;

static XNode *xn;
static int nxn, cxn;
static const char *wyz_file;

static int x_new (int parent, const char *nm, int len) {
	XNode *n;
	if (nxn == cxn) {
		cxn = cxn ? cxn * 2 : 1024;
		xn = realloc (xn, cxn * sizeof *xn);
		if (!xn) die (wyz_file, 0, "out of memory");
	}
	n = &xn [nxn];
	n->nm = malloc (len + 1);
	memcpy (n->nm, nm, len);
	n->nm [len] = 0;
	n->tx = 0;
	n->first = n->last = n->next = -1;
	n->nil = 0;
	if (parent >= 0) {
		if (xn [parent].last >= 0) xn [xn [parent].last].next = nxn;
		else xn [parent].first = nxn;
		xn [parent].last = nxn;
	}
	return nxn ++;
}

static void x_text (int nd, const char *s, int len) {
	/* entities: the five, and &#n; / &#xn; as UTF-8 */
	int old = xn [nd].tx ? (int) strlen (xn [nd].tx) : 0, i, o;
	char *t = realloc (xn [nd].tx, old + len + 1);
	if (!t) die (wyz_file, 0, "out of memory");
	o = old;
	for (i = 0; i < len; i ++) {
		if (s [i] == '&') {
			const char *e = memchr (s + i, ';', len - i);
			if (e) {
				int el = (int) (e - s - i - 1);
				const char *ent = s + i + 1;
				long c = -1;
				if (el == 2 && !strncmp (ent, "lt", 2)) c = '<';
				else if (el == 2 && !strncmp (ent, "gt", 2)) c = '>';
				else if (el == 3 && !strncmp (ent, "amp", 3)) c = '&';
				else if (el == 4 && !strncmp (ent, "quot", 4)) c = '"';
				else if (el == 4 && !strncmp (ent, "apos", 4)) c = '\'';
				else if (el > 1 && ent [0] == '#') c = (ent [1] == 'x' || ent [1] == 'X') ? strtol (ent + 2, 0, 16) : strtol (ent + 1, 0, 10);
				if (c >= 0) {
					if (c < 0x80) t [o ++] = (char) c;
					else t [o ++] = '?';     /* names only: no need for more */
					i += el + 1;
					continue;
				}
			}
		}
		t [o ++] = s [i];
	}
	t [o] = 0;
	xn [nd].tx = t;
}

static void x_parse (const char *s, int n) {
	int p = 0, ts = 0, sp = 0, stk [256];
	nxn = 0;
	stk [0] = x_new (-1, "#doc", 4);
	while (p < n) {
		if (s [p] != '<') { p ++; continue; }
		if (p > ts) {
			int j, blank = 1;
			for (j = ts; j < p; j ++) if ((unsigned char) s [j] > 32) { blank = 0; break; }
			if (!blank) x_text (stk [sp], s + ts, p - ts);
		}
		if (!strncmp (s + p, "<!--", 4)) {
			const char *q = strstr (s + p, "-->");
			if (!q) die (wyz_file, 0, "broken XML (a comment)");
			p = (int) (q - s) + 2;
		} else if (!strncmp (s + p, "<![CDATA[", 9)) {
			const char *q = strstr (s + p, "]]>");
			if (!q) die (wyz_file, 0, "broken XML (CDATA)");
			x_text (stk [sp], s + p + 9, (int) (q - s) - p - 9);
			p = (int) (q - s) + 2;
		} else if (s [p + 1] == '?' || s [p + 1] == '!') {
			const char *q = memchr (s + p, '>', n - p);
			if (!q) die (wyz_file, 0, "broken XML");
			p = (int) (q - s);
		} else if (s [p + 1] == '/') {
			const char *q = memchr (s + p, '>', n - p);
			if (!q) die (wyz_file, 0, "broken XML");
			if (sp > 0) sp --;
			p = (int) (q - s);
		} else {
			int q = p + 1, k = 0, empty, nl, nd;
			while (q < n) {
				if (k) { if (s [q] == k) k = 0; }
				else if (s [q] == '"' || s [q] == '\'') k = s [q];
				else if (s [q] == '>') break;
				q ++;
			}
			if (q >= n) die (wyz_file, 0, "broken XML (a tag not closed)");
			empty = s [q - 1] == '/';
			for (nl = 0; p + 1 + nl < q && (unsigned char) s [p + 1 + nl] > 32 && s [p + 1 + nl] != '/'; nl ++) ;
			nd = x_new (stk [sp], s + p + 1, nl);
			{
				/* xsi:nil="true" */
				int j;
				for (j = p; j + 10 <= q; j ++) if (!strncmp (s + j, "nil=\"true\"", 10)) xn [nd].nil = 1;
			}
			if (!empty) {
				if (sp >= 255) die (wyz_file, 0, "XML nested too deep");
				stk [++ sp] = nd;
			}
			p = q;
		}
		p ++;
		ts = p;
	}
}

static int x_child (int nd, const char *nm) {
	int c;
	if (nd < 0) return -1;
	for (c = xn [nd].first; c >= 0; c = xn [c].next) if (!strcmp (xn [c].nm, nm)) return c;
	return -1;
}

static int x_count (int nd) {
	int c, k = 0;
	if (nd < 0) return 0;
	for (c = xn [nd].first; c >= 0; c = xn [c].next) k ++;
	return k;
}

static const char *x_trim (int nd) {
	static char b [256];
	const char *t = xn [nd].tx ? xn [nd].tx : "";
	int n;
	while (*t && isspace ((unsigned char) *t)) t ++;
	snprintf (b, sizeof b, "%s", t);
	n = (int) strlen (b);
	while (n && isspace ((unsigned char) b [n - 1])) b [-- n] = 0;
	return b;
}

static long x_val (int nd) {
	long long v = strtoll (x_trim (nd), 0, 10);
	if (v == -2147483648LL) return NADA;
	return (long) v;
}

static long x_int (int nd, const char *nm, long def) {
	int c = x_child (nd, nm);
	if (c < 0 || xn [c].nil || !*x_trim (c)) return def;
	return x_val (c);
}

static int x_bool (int nd, const char *nm, int def) {
	int c = x_child (nd, nm);
	const char *t;
	if (c < 0) return def;
	t = x_trim (c);
	return !strcmp (t, "true") || !strcmp (t, "True");
}

static const char *x_str (int nd, const char *nm) {
	int c = x_child (nd, nm);
	if (c < 0 || !xn [c].tx) return "";
	return xn [c].tx;
}

/* the numbers of a list (<int>, <short>...); v gets max */
static int x_list (int nd, const char *nm, long *v, int max) {
	int c = x_child (nd, nm), d, k = 0;
	if (c < 0) return 0;
	for (d = xn [c].first; d >= 0 && k < max; d = xn [d].next) v [k ++] = x_val (d);
	return k;
}

/* a byte [] in base64 */
static int x_base64 (int nd, const char *nm, long *v, int max) {
	const char *s = x_str (nd, nm);
	unsigned long acc = 0;
	int bits = 0, k = 0;
	for (; *s && k < max; s ++) {
		int c = (unsigned char) *s, d;
		if (c >= 'A' && c <= 'Z') d = c - 'A';
		else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
		else if (c >= '0' && c <= '9') d = c - '0' + 52;
		else if (c == '+') d = 62;
		else if (c == '/') d = 63;
		else continue;
		acc = ((acc << 6) | d) & 0xFFFFFF;
		bits += 6;
		if (bits >= 8) { bits -= 8; v [k ++] = (acc >> bits) & 255; }
	}
	return k;
}

/* ====================================================================== */
/* The song                                                                */
/* ====================================================================== */

#define MAXCH 8
#define MAXV 4096

static long sTempo, sChannels, sLooped, sFx, sLoopTo;
static long sOrder [1024]; static int nOrder;
static int *patFirst, *patLen, nPats;
static long *lnFx, *lnTempo; static int nLines;
typedef struct { long oct, note, semi, hasvol, vol, ratio, style, active; char inst [16]; } Note;
static Note *nt;

static void read_song (int song) {
	int c, p, l, d, ch, k, nl, i;
	sTempo = x_int (song, "Tempo", 4);
	sChannels = x_int (song, "Channels", 3);
	if (sChannels < 1 || sChannels > MAXCH) die (wyz_file, 0, "an impossible number of channels");
	sLooped = x_bool (song, "Looped", 1);
	sFx = x_int (song, "FxChannel", 0);
	sLoopTo = x_int (song, "LoopToPattern", 0);
	nOrder = x_list (song, "PlayOrder", sOrder, 1024);
	if (!nOrder) die (wyz_file, 0, "the song has no play order");
	c = x_child (song, "Patterns");
	nPats = x_count (c);
	if (!nPats) die (wyz_file, 0, "the song has no patterns");
	patFirst = calloc (nPats, sizeof (int));
	patLen = calloc (nPats, sizeof (int));
	nLines = 0;
	for (p = xn [c].first; p >= 0; p = xn [p].next) nLines += x_count (x_child (p, "Lines"));
	if (!nLines) nLines = 1;
	lnFx = calloc (nLines, sizeof (long));
	lnTempo = calloc (nLines, sizeof (long));
	nt = calloc ((size_t) nLines * MAXCH, sizeof (Note));
	k = 0; nl = 0;
	for (p = xn [c].first; p >= 0; p = xn [p].next) {
		patFirst [k] = nl;
		l = x_child (p, "Lines");
		if (l >= 0) l = xn [l].first;
		i = 0;
		for (; l >= 0; l = xn [l].next) {
			lnFx [nl] = x_int (l, "Fx", NADA);
			lnTempo [nl] = x_int (l, "TempoModifier", 0);
			ch = 0;
			d = x_child (l, "Notes");
			if (d >= 0) d = xn [d].first;
			for (; ch < MAXCH; ch ++) {
				Note *e = &nt [nl * MAXCH + ch];
				if (d >= 0) {
					int env = x_child (d, "EnvData");
					e->oct = x_int (d, "Octave", NADA);
					e->note = x_int (d, "Note", 0);
					e->semi = x_int (d, "Seminote", 0);
					snprintf (e->inst, sizeof e->inst, "%s", x_str (d, "Instrument"));
					e->hasvol = x_int (d, "VolModifier", NADA) != NADA;
					e->vol = x_int (d, "VolModifier", 0);
					e->ratio = x_int (env, "FrequencyRatio", 8);
					e->style = x_int (env, "Style", 12);
					e->active = x_bool (env, "ActiveFrequencies", 0);
					d = xn [d].next;
				} else {
					e->oct = NADA; e->note = 0; e->semi = 0; e->inst [0] = 0;
					e->hasvol = 0; e->vol = 0; e->ratio = 8; e->style = 12; e->active = 0;
				}
			}
			nl ++; i ++;
		}
		patLen [k] = (int) x_int (p, "Length", i);
		if (patLen [k] > i) patLen [k] = i;
		k ++;
	}
	for (i = 0; i < nOrder; i ++)
		if (sOrder [i] < 0 || sOrder [i] >= nPats) die (wyz_file, 0, "the play order uses a pattern that isn't there (%ld)", sOrder [i]);
}

/* ====================================================================== */
/* The .mus (SongBinProvider.GenerateSong, tracker 2.0)                    */
/* ====================================================================== */

static const int longPuntillo [4] = { -1, 1, 2, 4 };

static int get_length (long *n) {
	if (*n >= 8) { *n -= 8; return 3; }
	if (*n >= 4) { *n -= 4; return 2; }
	if (*n >= 2) { *n -= 2; return 1; }
	if (*n == 1) { *n -= 1; return 0; }
	return 0;
}

static int get_note (long c) {
	switch ((int) c) {
	case 'C': return 0; case 'D': return 2; case 'E': return 4; case 'F': return 5;
	case 'G': return 7; case 'A': return 9; case 'B': return 11;
	}
	return 0;
}

/* a note (or silence) n lines long: the note, then shorter and shorter
   dots for the rest */
static long add_note (Buf *b, long n, int sil, long d, long ds, long o) {
	if (n > 0) {
		int l = get_length (&n), cl;
		if (sil) buf_add (b, (0x40 * l + 1) & 255);
		else buf_add (b, (int) ((12 * o + 0x40 * l + (d + ds) + 2) & 255));
		cl = l;
		while (n > 0 && cl >= 1) {
			while (n >= longPuntillo [cl]) { buf_add (b, (0x40 * cl + 0x3E) & 255); n -= longPuntillo [cl]; }
			cl --;
		}
	}
	return n;
}

/* a rhythm effect n lines long */
static long add_fx (Buf *b, long n, long fx) {
	if (n > 0) {
		int l = get_length (&n);
		if (fx != NADA) { buf_add (b, 0x7F); buf_add (b, (int) ((0x40 * l + fx) & 255)); }
		else buf_add (b, (0x40 * l + 1) & 255);
		while (n > 0) {
			if (n >= longPuntillo [l]) {
				while (n >= longPuntillo [l]) { buf_add (b, (0x40 * l + 0x3E) & 255); n -= longPuntillo [l]; }
			} else {
				l = get_length (&n);
				buf_add (b, (0x40 * l + 1) & 255);
			}
		}
	}
	return n;
}

static int saw_byte (const Note *e) {
	int r = e->active ? 1 : 0;
	if (e->ratio == 4) r |= 1 << 1; else if (e->ratio == 8) r |= 2 << 1; else if (e->ratio == 16) r |= 3 << 1;
	if (e->style == 10) r |= 1 << 3; else if (e->style == 12) r |= 2 << 3; else if (e->style == 14) r |= 3 << 3;
	return r;
}

static int ci_eq (const char *a, const char *b) {
	for (; *a && *b; a ++, b ++) if (toupper ((unsigned char) *a) != toupper ((unsigned char) *b)) return 0;
	return *a == *b;
}

static void generate_song (Buf *out) {
	Buf chans = {0}, bf = {0};
	long loops [MAXCH + 1] = {0};
	int ch, pi, li, i, mx = 1;
	unsigned char *tempoUsed;
	for (i = 0; i < nPats; i ++) if (patLen [i] > mx) mx = patLen [i];
	tempoUsed = calloc ((size_t) nOrder * mx + 1, 1);

	for (ch = 0; ch < sChannels; ch ++) {
		Buf bp = {0};
		long noteLen = 0, o = 0, d = 0, ds = 0, firstOff = -1;
		int sil = 0, calc = 0, hasLastEnv = 0;
		char lastI [16] = "";
		long lastRatio = 0, lastStyle = 0, lastActive = 0;
		for (pi = 0; pi < nOrder; pi ++) {
			if (sLooped && pi == sLoopTo) { calc = 1; firstOff = 0; }
			for (li = 0; li < patLen [sOrder [pi]]; li ++) {
				int ln = patFirst [sOrder [pi]] + li;
				Note *e = &nt [ln * MAXCH + ch];
				long tmod = 0;
				int hasO = e->oct != NADA, hasN = e->note != 0, hasS = e->semi != 0, hasI = e->inst [0] != 0;
				if (hasO || hasN || hasS || hasI) {
					if (noteLen > 0) noteLen = add_note (&bp, noteLen, sil, d, ds, o);
					if (calc && sLooped) { loops [ch] = bp.n; firstOff += li; calc = 0; }
				}
				if (hasO) o = e->oct - 2;
				if (hasN) {
					ds = 0;
					if (e->note == 'P') sil = 1;
					else { sil = 0; d = get_note (e->note); }
					if (!tempoUsed [pi * mx + li]) {
						tmod = lnTempo [ln];
						if (tmod) tempoUsed [pi * mx + li] = 1;
					}
				}
				if (hasS) ds = e->semi == '+' ? 1 : -1;
				if (hasI || e->hasvol || tmod) {
					int isSaw = hasI && ci_eq (e->inst, "R");
					if (e->hasvol || strcmp (e->inst, lastI) ||
					    (isSaw && !(hasLastEnv && lastRatio == e->ratio && lastStyle == e->style && lastActive == e->active))) {
						if (ci_eq (e->inst, "R")) {
							buf_add (&bp, 0xBF);
							buf_add (&bp, saw_byte (e));
							hasLastEnv = 1; lastRatio = e->ratio; lastStyle = e->style; lastActive = e->active;
						} else {
							int hb;
							buf_add (&bp, 0x3F);
							buf_add (&bp, atoi (hasI ? e->inst : lastI) & 255);
							hb = (int) (e->vol & 0x1F);
							if (tmod == -1) hb |= 1 << 5;
							if (tmod == 1) hb |= 1 << 6;
							buf_add (&bp, hb);
							hasLastEnv = 0;
						}
						if (hasI) snprintf (lastI, sizeof lastI, "%s", e->inst);
					}
				}
				noteLen ++;
			}
			if (calc) firstOff += patLen [sOrder [pi]];
		}
		if (noteLen > 0 && bp.n > 0)
			noteLen = add_note (&bp, noteLen + (sLooped && firstOff >= 0 ? firstOff : 0), sil, d, ds, o);
		if (calc) loops [ch] = bp.n;
		if (!bp.n) buf_add (&bp, 0xC1);
		buf_addn (&chans, bp.b, bp.n);
		buf_add (&chans, 0);
		free (bp.b);
	}

	/* the rhythm effects channel */
	{
		long curFx = NADA, noteLen = 0, firstOff = -1;
		int calc = 0;
		for (pi = 0; pi < nOrder; pi ++) {
			if (sLooped && pi == sLoopTo) { calc = 1; firstOff = 0; }
			for (li = 0; li < patLen [sOrder [pi]]; li ++) {
				int ln = patFirst [sOrder [pi]] + li;
				if (lnFx [ln] != NADA && noteLen > 0) noteLen = add_fx (&bf, noteLen, curFx);
				if (lnFx [ln] != NADA) {
					curFx = lnFx [ln];
					if (sLooped && calc) { calc = 0; firstOff += li; loops [sChannels] = bf.n; }
				}
				noteLen ++;
			}
			if (calc) firstOff += patLen [sOrder [pi]];
		}
		if (noteLen > 0 && curFx >= 0)
			noteLen = add_fx (&bf, noteLen + (sLooped && firstOff >= 0 ? firstOff : 0), curFx);
		if (calc) loops [sChannels] = bf.n;
		if (!bf.n) buf_add (&bf, 0xC1);
		buf_addn (&chans, bf.b, bf.n);
		buf_add (&chans, 0);
		buf_add (&chans, 0);
		free (bf.b);
	}

	/* the header: tempo, [channels | FX channel | loop], 0, 0, the loops */
	buf_add (out, (int) (sTempo & 255));
	buf_add (out, (int) ((sLooped ? 1 : 0) | ((sFx & 7) << 1) | ((sChannels & 7) << 4)));
	buf_add (out, 0);
	buf_add (out, 0);
	for (i = 0; i <= sChannels; i ++) { buf_add (out, (int) (loops [i] & 255)); buf_add (out, (int) ((loops [i] >> 8) & 255)); }
	buf_addn (out, chans.b, chans.n);
	free (chans.b);
	free (tempoUsed);
}

/* ====================================================================== */
/* Instruments and rhythm effects (GenerateInstrumentsAndFX), z80asm       */
/* ====================================================================== */

static void aprintf (Buf *b, const char *fmt, ...) {
	char t [1024];
	va_list ap;
	int n;
	va_start (ap, fmt);
	n = vsnprintf (t, sizeof t, fmt, ap);
	va_end (ap);
	if (n > (int) sizeof t - 1) n = sizeof t - 1;
	buf_addn (b, (const unsigned char *) t, n);
}

static int is_num (const char *s) {
	int j;
	if (!*s) return 0;
	for (j = 0; s [j]; j ++) if (!isdigit ((unsigned char) s [j]) && !(j == 0 && s [j] == '-')) return 0;
	return 1;
}

static void generate_asm (int song, Buf *o) {
	static long v [MAXV], pitch [MAXV], noises [MAXV], freqs [MAXV], envF [MAXV], envT [MAXV];
	int have [256], c, it, k, j, n, maxId;
	char id [64];

	/* the instrument table: PAUTA_n or 0 up to the highest number ("R" is not one) */
	memset (have, 0, sizeof have);
	maxId = -1;
	c = x_child (song, "Instruments");
	for (it = c >= 0 ? xn [c].first : -1; it >= 0; it = xn [it].next) {
		snprintf (id, sizeof id, "%s", x_str (it, "ID"));
		{
			char *t = id; while (isspace ((unsigned char) *t)) t ++;
			memmove (id, t, strlen (t) + 1);
			for (j = (int) strlen (id); j && isspace ((unsigned char) id [j - 1]); j --) id [j - 1] = 0;
		}
		if (is_num (id)) {
			k = atoi (id);
			if (k >= 0 && k <= 255) { have [k] = 1; if (k > maxId) maxId = k; }
		}
	}
	aprintf (o, "\t.TABLA_PAUTAS\n\t\tdefw ");
	if (maxId < 0) aprintf (o, "0");
	for (k = 0; k <= maxId; k ++) {
		if (k) aprintf (o, ", ");
		if (have [k]) aprintf (o, "PAUTA_%d", k); else aprintf (o, "0");
	}
	aprintf (o, "\n");

	memset (have, 0, sizeof have);
	maxId = -1;
	c = x_child (song, "Effects");
	for (it = c >= 0 ? xn [c].first : -1; it >= 0; it = xn [it].next) {
		k = (int) x_int (it, "ID", -1);
		if (k >= 0 && k <= 255) { have [k] = 1; if (k > maxId) maxId = k; }
	}
	aprintf (o, "\t.TABLA_SONIDOS\n\t\tdefw ");
	if (maxId < 0) aprintf (o, "0");
	for (k = 0; k <= maxId; k ++) {
		if (k) aprintf (o, ", ");
		if (have [k]) aprintf (o, "SONIDO%d", k); else aprintf (o, "0");
	}
	aprintf (o, "\n");

	/* the instruments: volume and pitch a step; then 128 + steps back (if
	   it loops) or 0,129 */
	c = x_child (song, "Instruments");
	for (it = c >= 0 ? xn [c].first : -1; it >= 0; it = xn [it].next) {
		const char *s = x_str (it, "ID");
		if (!strcmp (s, "R") || !is_num (s)) continue;
		aprintf (o, "\t.PAUTA_%s\n\t\tdefb ", s);
		n = x_base64 (it, "Volumes", v, MAXV);
		memset (pitch, 0, sizeof (long) * (n + 1));
		x_list (it, "PitchModifiers", pitch, MAXV);
		for (j = 0; j < n; j ++) aprintf (o, "%ld, %ld, ", v [j], pitch [j]);
		if (x_bool (it, "Looped", 0)) aprintf (o, "%ld\n", (0x80 + n - x_int (it, "LoopStart", 0)) & 255);
		else aprintf (o, "0, 129\n");
	}

	/* the rhythm effects: per step, frequency (low byte), frequency (high
	   nibble) and volume, noise; noise with bit 7: the envelope, 3 bytes
	   more. 255 ends */
	c = x_child (song, "Effects");
	for (it = c >= 0 ? xn [c].first : -1; it >= 0; it = xn [it].next) {
		aprintf (o, "\t.SONIDO%ld\n\t\tdefb ", x_int (it, "ID", 0));
		n = x_base64 (it, "Volumes", v, MAXV);
		memset (noises, 0, sizeof (long) * (n + 1));
		memset (freqs, 0, sizeof (long) * (n + 1));
		memset (envF, 0, sizeof (long) * (n + 1));
		memset (envT, 0, sizeof (long) * (n + 1));
		x_base64 (it, "Noises", noises, MAXV);
		x_list (it, "Frequencies", freqs, MAXV);
		x_list (it, "EnvFreqs", envF, MAXV);
		x_base64 (it, "EnvTypes", envT, MAXV);
		for (j = 0; j < n; j ++) {
			aprintf (o, "%ld, %ld, %ld, ", freqs [j] & 0xFF, (((freqs [j] & 0xF00) >> 4) + v [j]) & 255, noises [j] & 255);
			if (noises [j] & 0x80) aprintf (o, "%ld, %ld, %ld, ", envF [j] & 0xFF, (envF [j] & 0xF00) >> 8, envT [j] & 255);
		}
		aprintf (o, "255\n");
	}
}

/* ====================================================================== */

static void free_all (void) {
	int i;
	for (i = 0; i < nxn; i ++) { free (xn [i].nm); free (xn [i].tx); }
	nxn = 0;
	free (patFirst); free (patLen); free (lnFx); free (lnTempo); free (nt);
	patFirst = patLen = 0; lnFx = lnTempo = 0; nt = 0;
}

/* path: a .wyz. mus gets the song; ins (if not 0) the instrument and
   rhythm effect tables as z80asm (TABLA_PAUTAS, TABLA_SONIDOS, PAUTA_n,
   SONIDOn) */
void wyz_convert (const char *path, Buf *mus, Buf *ins) {
	FILE *f;
	unsigned char *raw;
	char *txt;
	long len;
	int tlen, song;
	wyz_file = path;
	f = fopen (path, "rb");
	if (!f) die (path, 0, "can't open it");
	fseek (f, 0, SEEK_END);
	len = ftell (f);
	fseek (f, 0, SEEK_SET);
	if (len < 4) { fclose (f); die (path, 0, "empty"); }
	raw = malloc (len);
	if (!raw || fread (raw, 1, len, f) != (size_t) len) { fclose (f); die (path, 0, "can't read it"); }
	fclose (f);
	if (raw [0] == 0x1F && raw [1] == 0x8B) {
		int flg = raw [3], p = 10;
		if (raw [2] != 8) die (path, 0, "a gzip that isn't deflate");
		if (flg & 4) p += 2 + (raw [p] | (raw [p + 1] << 8));
		if (flg & 8) { while (p < len && raw [p]) p ++; p ++; }
		if (flg & 16) { while (p < len && raw [p]) p ++; p ++; }
		if (flg & 2) p += 2;
		if (p >= len) die (path, 0, "a broken gzip");
		txt = stbi_zlib_decode_noheader_malloc ((const char *) raw + p, (int) (len - p), &tlen);
		if (!txt) die (path, 0, "can't uncompress it");
	} else {
		txt = malloc (len + 1);
		memcpy (txt, raw, len);
		tlen = (int) len;
	}
	free (raw);
	{
		int off = (tlen >= 3 && (unsigned char) txt [0] == 0xEF && (unsigned char) txt [1] == 0xBB && (unsigned char) txt [2] == 0xBF) ? 3 : 0;
		x_parse (txt + off, tlen - off);
	}
	free (txt);
	song = x_child (0, "Song");
	if (song < 0) die (path, 0, "not a WYZ Tracker song");
	read_song (song);
	generate_song (mus);
	if (ins) generate_asm (song, ins);
	free_all ();
}
