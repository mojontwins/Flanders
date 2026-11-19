/*
 * TOTETE tools - roomzx0.c
 * COMPRESS_ROOMS: each room packed with ZX0 on its own (one room is
 * drawn at a time), against a dictionary of common byte strings kept,
 * unpacked, right before the engine's room buffer (ZX0's prefix mode).
 * A room is stored packed only when that is smaller (bit 15 of its
 * rooms_off entry says so). The costs: the dictionary, the buffer (the
 * largest room) and the decompressor; the converter picks the dictionary
 * size that saves the most, and says when nothing is saved.
 */
#include "project.h"
#include "vendor/zx0/zx0.h"
#include <stdlib.h>
#include <string.h>

#define DZX0_SIZE       68              /* dzx0_standard */
#define MAX_OFFSET_ZX0  32640

/* data packed after the prefix dict (n bytes) -> out; its size */
static int pack (const unsigned char *dict, int nd, const unsigned char *data, int n, unsigned char **out) {
	unsigned char *in = malloc (nd + n);
	int size, delta;
	BLOCK *opt;
	if (!in) die (0, 0, "out of memory");
	memcpy (in, dict, nd);
	memcpy (in + nd, data, n);
	opt = optimize (in, nd + n, nd, MAX_OFFSET_ZX0);
	*out = compress (opt, in, nd + n, nd, FALSE, TRUE, &size, &delta);
	free (in);
	return size;
}

/* the dictionary: the commonest 8 byte strings, one after another */
static int make_dict (const unsigned char *all, int n, int size, unsigned char *dict) {
	int *count, i, j, k = 0;
	char *taken;
	if (n < 8) return 0;
	count = calloc (n, sizeof (int));
	taken = calloc (n, 1);
	if (!count || !taken) die (0, 0, "out of memory");
	for (i = 0; i + 8 <= n; i ++)              /* how often each 8-gram is there */
		for (j = 0; j + 8 <= n; j ++)
			if (!memcmp (all + i, all + j, 8)) count [i] ++;
	while (k + 8 <= size) {
		int best = -1;
		for (i = 0; i + 8 <= n; i ++) if (!taken [i] && count [i] > 1 && (best < 0 || count [i] > count [best])) best = i;
		if (best < 0) break;
		memcpy (dict + k, all + best, 8);
		k += 8;
		for (i = 0; i + 8 <= n; i ++) if (!memcmp (all + i, all + best, 8)) taken [i] = 1;
	}
	free (count);
	free (taken);
	return k;
}

/* rooms: nout rooms at roff [] in data (n bytes). On saving something:
   rewrites data and roff (bit 15: packed), fills dict / ndict and the
   buffer size, returns 1. */
int rooms_compress (Buf *data, int *roff, int nout, unsigned char *dict, int *ndict, int *bufsize) {
	static const int SIZES [] = { 0, 64, 128, 256 };
	int s, i, best = -1, best_net = 0, maxroom = 0, raw = data->n;
	unsigned char d [256];
	int nd;
	for (i = 0; i < nout; i ++) {
		int len = (i + 1 < nout ? roff [i + 1] : data->n) - roff [i];
		if (len > maxroom) maxroom = len;
	}
	for (s = 0; s < 4; s ++) {
		int total = 0, net;
		nd = make_dict (data->b, data->n, SIZES [s], d);
		if (SIZES [s] && nd < SIZES [s] / 2) continue;
		for (i = 0; i < nout; i ++) {
			int len = (i + 1 < nout ? roff [i + 1] : data->n) - roff [i];
			unsigned char *o;
			int k = pack (d, nd, data->b + roff [i], len, &o);
			free (o);
			total += k < len ? k : len;
		}
		net = raw - (total + nd + maxroom + DZX0_SIZE);
		if (net > best_net) { best_net = net; best = s; }
	}
	if (best < 0) {
		warn ("config.h", 0, "COMPRESS_ROOMS saves nothing here (%d rooms, %d bytes): they stay as they are", nout, raw);
		return 0;
	}
	{
		Buf out = { 0 };
		int packed = 0;
		nd = make_dict (data->b, data->n, SIZES [best], d);
		for (i = 0; i < nout; i ++) {
			int len = (i + 1 < nout ? roff [i + 1] : data->n) - roff [i];
			unsigned char *o;
			int k = pack (d, nd, data->b + roff [i], len, &o);
			int at = out.n;
			if (k < len) { buf_addn (&out, o, k); packed ++; roff [i] = 0x8000 | at; }
			else { buf_addn (&out, data->b + roff [i], len); roff [i] = at; }
			free (o);
		}
		if (out.n >= 0x8000) die (0, 0, "COMPRESS_ROOMS: the rooms take more than 32K");
		info ("totete: COMPRESS_ROOMS: %d of %d rooms packed, %d -> %d bytes, dictionary %d, buffer %d: %d bytes saved",
		      packed, nout, raw, out.n, nd, maxroom, best_net);
		free (data->b);
		*data = out;
	}
	memcpy (dict, d, nd);
	*ndict = nd;
	*bufsize = maxroom;
	return 1;
}
