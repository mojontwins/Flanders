/*
 * TOTETE tools - sfx.c
 * The sound effects: sound/sfx.txt (or the engine's sound/sfx.txt if the
 * game has none), for sfx_player.h (engine). sfxcnv's job (Mojon Twins,
 * MK1 v3.2), in C, with its exact preview.
 *
 *   # comment
 *   sfx NAME [priority]        a new effect: SFX_NAME = its number, in order
 *       tone  frames pitch [slide]
 *       noise frames pitch [slide]
 *       rest  frames
 *
 * frames: 50 Hz ticks (1-255). pitch: in Hz ("440") or as the player's
 * period ("p40"): half wave = 21 * period + ~215 T-states; 1 (~7 kHz) to
 * 245 (~330 Hz). slide: added to the period every tick (+ lower, - higher).
 * The engine needs the effects named in engine/sound/required.txt.
 */
#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define CPU_CLOCK       3500000
#define T_INT           69888           /* T-states between interrupts */
#define T_UNIT          21              /* T-states per period unit */
#define T_TONE          215             /* the rest of a tone half wave */
#define T_NOISE         255             /* ... of a noise half wave */

int sfx_pitch (const char *s) {
	double p;
	if (*s == 'p' || *s == 'P') p = atof (s + 1);
	else {
		double hz = atof (s);
		if (hz <= 0) return -1;
		p = ((CPU_CLOCK / (2 * hz)) - T_TONE) / T_UNIT + 0.5;
	}
	if (p < 1) p = 1;
	if (p > 245) p = 245;
	return (int) p;
}

void sfx_read (Project *p) {
	char path [1100];
	Lines ls;
	int i;
	Sfx *cur = 0;
	p->nsfx = 0;
	path_join (path, p->dir, "sound/sfx.txt");
	if (!lines_read (&ls, path)) {
		path_join (path, p->engine, p->cpc ? "cpc/sfx.txt" : "sound/sfx.txt");
		if (!lines_read (&ls, path)) die (path, 0, "missing (the game has no sound/sfx.txt either)");
	}
	snprintf (p->sfx_file, sizeof p->sfx_file, "%s", path);
	for (i = 0; i < ls.n; i ++) {
		char *w [8];
		int n = split (ls.l [i], w, 8);
		if (!n) continue;
		if (!strcasecmp (w [0], "sfx")) {
			int j;
			if (n < 2) die (path, i + 1, "sfx NAME [priority]");
			if (p->nsfx == MAX_SFX) die (path, i + 1, "more than %d effects", MAX_SFX);
			cur = &p->sfx [p->nsfx ++];
			memset (cur, 0, sizeof (Sfx));
			for (j = 0; w [1][j] && j < 31; j ++)
				cur->name [j] = isalnum ((unsigned char) w [1][j]) ? toupper ((unsigned char) w [1][j]) : '_';
			cur->prio = n > 2 ? num (w [2], 255) : 0;
			if (cur->prio < 0) die (path, i + 1, "priority: 0-255");
			for (j = 0; j < p->nsfx - 1; j ++)
				if (!strcmp (p->sfx [j].name, cur->name)) die (path, i + 1, "sfx %s twice", cur->name);
			cur->line = i + 1;
		} else if (!strcasecmp (w [0], "tone") || !strcasecmp (w [0], "noise") || !strcasecmp (w [0], "rest")) {
			SfxStep *st;
			if (!cur) die (path, i + 1, "a step before the first sfx");
			if (cur->nsteps == MAX_SFX_STEPS) die (path, i + 1, "more than %d steps", MAX_SFX_STEPS);
			st = &cur->step [cur->nsteps ++];
			if (n < 2) die (path, i + 1, "%s FRAMES ...", w [0]);
			st->frames = atoi (w [1]);
			if (st->frames < 1) st->frames = 1;
			if (st->frames > 255) st->frames = 255;
			st->period = 1; st->slide = 0; st->flags = 0; st->vol = 15; st->vslide = 0;
			if (!strcasecmp (w [0], "rest")) st->flags = 2;
			else if (p->cpc) {
				int j;
				if (n < 3) die (path, i + 1, "%s FRAMES %s [SLIDE] [vVOLUME] [vsVOLSLIDE]", w [0], strcasecmp (w [0], "noise") ? "PITCH" : "NOISE");
				if (!strcasecmp (w [0], "noise")) {
					st->flags = 1;
					st->period = num (w [2], 31);
					if (st->period < 1) die (path, i + 1, "noise: 1 to 31");
				} else {
					st->period = cpc_pitch (w [2]);
					if (st->period < 0) die (path, i + 1, "%s: a pitch in Hz, or pNN (1-4095)", w [2]);
				}
				for (j = 3; j < n; j ++) {
					if ((w [j][0] == 'v' || w [j][0] == 'V') && (w [j][1] == 's' || w [j][1] == 'S')) {
						st->vslide = atoi (w [j] + 2);
						if (st->vslide < -15 || st->vslide > 15) die (path, i + 1, "volume slide: -15 to 15");
					} else if (w [j][0] == 'v' || w [j][0] == 'V') {
						st->vol = num (w [j] + 1, 15);
						if (st->vol < 0) die (path, i + 1, "volume: v0 to v15");
					} else {
						st->slide = atoi (w [j]);
						if (st->slide < -128 || st->slide > 127) die (path, i + 1, "slide: -128 to 127");
					}
				}
			} else {
				if (n < 3) die (path, i + 1, "%s FRAMES PITCH [SLIDE]", w [0]);
				st->period = sfx_pitch (w [2]);
				if (st->period < 0) die (path, i + 1, "%s: a pitch in Hz, or pNN", w [2]);
				if (n > 3) st->slide = atoi (w [3]);
				if (st->slide < -128 || st->slide > 127) die (path, i + 1, "slide: -128 to 127");
				if (!strcasecmp (w [0], "noise")) st->flags = 1;
			}
		} else die (path, i + 1, "what is %s? (sfx, tone, noise, rest)", w [0]);
	}
	for (i = 0; i < p->nsfx; i ++)
		if (!p->sfx [i].nsteps) die (path, p->sfx [i].line, "sfx %s has no steps", p->sfx [i].name);

	/* what the engine needs */
	path_join (path, p->engine, "sound/required.txt");
	if (lines_read (&ls, path))
		for (i = 0; i < ls.n; i ++) {
			char *w [4];
			int j, n = split (ls.l [i], w, 4);
			if (!n) continue;
			for (j = 0; j < p->nsfx; j ++) if (!strcasecmp (p->sfx [j].name, w [0])) break;
			if (j == p->nsfx) die (p->sfx_file, 0, "the engine needs an effect called %s", w [0]);
		}
}

int sfx_index (Project *p, const char *name) {
	int i;
	for (i = 0; i < p->nsfx; i ++) if (!strcasecmp (p->sfx [i].name, name)) return i;
	return -1;
}

/* SFX_* and sfx_table, for assets.h */
void sfx_write (Project *p, FILE *f, int asm_part) {
	int i, j;
	if (!asm_part) {
		for (i = 0; i < p->nsfx; i ++) fprintf (f, "#define SFX_%s %d\n", p->sfx [i].name, i);
		fprintf (f, "#define SFX_COUNT %d\n", p->nsfx);
		return;
	}
	fprintf (f, "\t._sfx_table\n");
	for (i = 0; i < p->nsfx; i ++) fprintf (f, "\t\tdefw sfx_d_%d\n", i);
	for (i = 0; i < p->nsfx; i ++) {
		Sfx *s = &p->sfx [i];
		fprintf (f, "\t.sfx_d_%d\t\t\t\t; %s\n\t\tdefb %d\n", i, s->name, s->prio);
		for (j = 0; j < s->nsteps; j ++)
			fprintf (f, "\t\tdefb %d, %d, %d, %d\n", s->step [j].frames, s->step [j].period,
			         s->step [j].slide & 255, s->step [j].flags);
		fprintf (f, "\t\tdefb 0\n");
	}
}

/* ====================================================================== */
/* The preview: the same as the player. Each game frame is faps           */
/* interrupts; the game takes (100 - idle) % of it, then the sound plays  */
/* until the frame ends (at least `slice` units). The ISR advances the    */
/* effect every T_INT T-states. Speaker levels 0/1 at `rate` Hz.          */
/* ====================================================================== */

typedef struct {
	const Sfx *s;
	int playing, stp, frames, period, slide, flags, end_ticks;
} Pl;

static void pl_tick (Pl *z) {
	if (!z->playing) { z->end_ticks --; return; }
	if (-- z->frames == 0) {
		if (++ z->stp >= z->s->nsteps) z->playing = 0;
		else {
			const SfxStep *st = &z->s->step [z->stp];
			z->frames = st->frames; z->period = st->period; z->slide = st->slide; z->flags = st->flags;
		}
	} else {
		z->period += z->slide;
		if (z->period < 1) z->period = 1;
		if (z->period > 245) z->period = 245;
	}
}

typedef struct {
	unsigned char *b;
	int n, cap, rate;
} Wave;

static void speaker (Wave *w, double t0, double t1, int level) {
	int s0 = (int) (t0 * w->rate / CPU_CLOCK), s1 = (int) (t1 * w->rate / CPU_CLOCK), s;
	if (s1 > w->cap) s1 = w->cap;
	for (s = s0; s < s1; s ++) w->b [s] = (unsigned char) level;
	if (s1 > w->n) w->n = s1;
}

int sfx_render (const Sfx *s, int idle, int slice, int faps, int rate, unsigned char **out) {
	Pl z;
	Wave w;
	double t = 0, t_int = T_INT, t_frame, t_busy, t_half;
	int level = 0, lfsr = 1, budget, toggle;
	memset (&z, 0, sizeof z);
	w.rate = rate; w.cap = rate * 10; w.n = 0;
	w.b = calloc (w.cap, 1);
	if (!w.b) die (0, 0, "out of memory");
	z.s = s; z.playing = 1; z.end_ticks = 25;
	z.frames = s->step [0].frames; z.period = s->step [0].period;
	z.slide = s->step [0].slide; z.flags = s->step [0].flags;
	do {
		/* a game frame: the game is busy first */
		t_frame = t + faps * T_INT;
		t_busy = t + (faps * (double) T_INT) * (100 - idle) / 100;
		budget = slice;
		speaker (&w, t, t_busy, level);
		t = t_busy;
		while (t_int <= t) { pl_tick (&z); t_int += T_INT; }
		/* idle: the sound until the frame is over (and the slice done) */
		for (;;) {
			if (!z.playing || (z.flags & 2)) {
				if (t >= t_frame) break;
				speaker (&w, t, t_int, level);
				t = t_int;
			} else {
				if (budget <= 0 && t >= t_frame) break;
				t_half = T_UNIT * z.period + ((z.flags & 1) ? T_NOISE : T_TONE);
				speaker (&w, t, t + t_half, level);
				t += t_half;
				budget -= z.period + 10;
				toggle = 1;
				if (z.flags & 1) {
					toggle = lfsr & 1;
					lfsr >>= 1;
					if (toggle) lfsr ^= 0xB8;
				}
				if (toggle) level = 1 - level;
			}
			while (t_int <= t) { pl_tick (&z); t_int += T_INT; }
		}
		if (t > t_frame) t_frame = t;
		t = t_frame;
	} while (z.end_ticks > 0 && w.n < w.cap);
	*out = w.b;
	return w.n;
}

/* 8 bit mono WAV of speaker levels 0/1 */
int wav_write8 (const char *path, const unsigned char *lv, int n, int rate) {
	FILE *f = fopen (path, "wb");
	unsigned char h [44];
	int i;
	if (!f) return 0;
	memcpy (h, "RIFF\0\0\0\0WAVEfmt \20\0\0\0\1\0\1\0\0\0\0\0\0\0\0\0\1\0\10\0data\0\0\0\0", 44);
	h [4] = (36 + n) & 255; h [5] = ((36 + n) >> 8) & 255; h [6] = ((36 + n) >> 16) & 255; h [7] = (36 + n) >> 24;
	h [24] = rate & 255; h [25] = (rate >> 8) & 255; h [26] = (rate >> 16) & 255;
	h [28] = rate & 255; h [29] = (rate >> 8) & 255; h [30] = (rate >> 16) & 255;
	h [40] = n & 255; h [41] = (n >> 8) & 255; h [42] = (n >> 16) & 255; h [43] = n >> 24;
	fwrite (h, 1, 44, f);
	for (i = 0; i < n; i ++) fputc (lv [i] ? 176 : 128, f);
	fclose (f);
	return 1;
}

/* ====================================================================== */
/* CPC: an effect as the PSG plays it (AY-3-8912 at 1 MHz): the frames    */
/* the WYZ player gets (cpc_sfx_frames), each a 50th of a second of tone  */
/* (62500 / period Hz) and/or noise at its volume. 8-bit unsigned PCM.    */
/* ====================================================================== */

int sfx_render_ay (const Sfx *s, int rate, unsigned char **out) {
	static const double vol [16] = { 0, 0.0078, 0.011, 0.016, 0.023, 0.033, 0.046, 0.066,
	                                 0.094, 0.13, 0.19, 0.26, 0.37, 0.53, 0.75, 1.0 };
	unsigned char fr [3 * 4096];
	int nf = cpc_sfx_frames (s, fr, sizeof fr) / 3, f, i, n = 0, spf = rate / 50;
	unsigned char *o = malloc ((size_t) (nf + 5) * spf + 1);
	double tph = 0, nph = 0;
	unsigned lfsr = 1, nbit = 1;
	int tone = 0;
	if (!o) die (0, 0, "out of memory");
	for (f = 0; f < nf; f ++) {
		int per = fr [f * 3] | ((fr [f * 3 + 1] >> 4) << 8), v = fr [f * 3 + 1] & 15, nz = fr [f * 3 + 2] & 31;
		double tf = per ? 62500.0 / per : 0, nfq = nz ? 62500.0 / nz : 0, a = vol [v];
		for (i = 0; i < spf; i ++) {
			int on = 1;
			if (per) {
				tph += tf * 2 / rate;
				while (tph >= 1) { tph -= 1; tone = !tone; }
				on = tone;
			}
			if (nz) {
				nph += nfq / rate;
				while (nph >= 1) {
					nph -= 1;
					nbit = ((lfsr ^ (lfsr >> 3)) & 1);
					lfsr = (lfsr >> 1) | (nbit << 16);
				}
				on = per > 1 ? (on & nbit) : nbit;
			}
			o [n ++] = (unsigned char) (128 + (on ? 1 : -1) * a * 90);
		}
	}
	for (i = 0; i < spf * 5; i ++) o [n ++] = 128;
	*out = o;
	return n;
}

/* 8 bit unsigned PCM to WAV */
int wav_write_pcm8 (const char *path, const unsigned char *pcm, int n, int rate) {
	FILE *f = fopen (path, "wb");
	unsigned char h [44];
	if (!f) return 0;
	memcpy (h, "RIFF\0\0\0\0WAVEfmt \20\0\0\0\1\0\1\0\0\0\0\0\0\0\0\0\1\0\10\0data\0\0\0\0", 44);
	h [4] = (36 + n) & 255; h [5] = ((36 + n) >> 8) & 255; h [6] = ((36 + n) >> 16) & 255; h [7] = ((36 + n) >> 24) & 255;
	h [24] = rate & 255; h [25] = (rate >> 8) & 255; h [26] = (rate >> 16) & 255;
	h [28] = rate & 255; h [29] = (rate >> 8) & 255; h [30] = (rate >> 16) & 255;
	h [40] = n & 255; h [41] = (n >> 8) & 255; h [42] = (n >> 16) & 255; h [43] = (n >> 24) & 255;
	fwrite (h, 1, 44, f);
	fwrite (pcm, 1, n, f);
	fclose (f);
	return 1;
}
