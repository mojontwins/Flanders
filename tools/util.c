/*
 * TOTETE tools - util.c
 */
#include "util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* where messages go, and where an error jumps (see util.h) */
static void log_stdout (int kind, const char *msg) {
	if (kind == TT_INFO) printf ("%s\n", msg);
	else fprintf (stderr, "%s%s\n", kind == TT_WARN ? "warning: " : "", msg);
}
void (*tt_log) (int kind, const char *msg) = log_stdout;
jmp_buf *tt_on_error;
char tt_error [1024];

static void vmsg (char *o, size_t n, const char *file, int line, const char *fmt, va_list ap) {
	int k = 0;
	if (file && line) k = snprintf (o, n, "%s:%d: ", file, line);
	else if (file) k = snprintf (o, n, "%s: ", file);
	if (k < 0) k = 0;
	if ((size_t) k < n) vsnprintf (o + k, n - k, fmt, ap);
}

void die (const char *file, int line, const char *fmt, ...) {
	va_list ap;
	va_start (ap, fmt);
	vmsg (tt_error, sizeof tt_error, file, line, fmt, ap);
	va_end (ap);
	if (tt_on_error) longjmp (*tt_on_error, 1);
	tt_log (TT_ERROR, tt_error);
	exit (1);
}

void warn (const char *file, int line, const char *fmt, ...) {
	char m [1024];
	va_list ap;
	va_start (ap, fmt);
	vmsg (m, sizeof m, file, line, fmt, ap);
	va_end (ap);
	tt_log (TT_WARN, m);
}

void info (const char *fmt, ...) {
	char m [1024];
	va_list ap;
	va_start (ap, fmt);
	vsnprintf (m, sizeof m, fmt, ap);
	va_end (ap);
	tt_log (TT_INFO, m);
}

void buf_add (Buf *bf, int v) {
	if (bf->n == bf->cap) {
		bf->cap = bf->cap ? bf->cap * 2 : 256;
		bf->b = realloc (bf->b, bf->cap);
		if (!bf->b) die (0, 0, "out of memory");
	}
	bf->b [bf->n ++] = (unsigned char) v;
}

void buf_addn (Buf *bf, const unsigned char *p, int n) {
	int i;
	for (i = 0; i < n; i ++) buf_add (bf, p [i]);
}

int lines_read (Lines *ls, const char *path) {
	FILE *f = fopen (path, "rb");
	char *all, *p, *s;
	long sz;
	int cap = 0;
	ls->l = 0; ls->n = 0; ls->name = path;
	if (!f) return 0;
	fseek (f, 0, SEEK_END);
	sz = ftell (f);
	fseek (f, 0, SEEK_SET);
	all = malloc (sz + 1);
	if (!all) die (0, 0, "out of memory");
	if (fread (all, 1, sz, f) != (size_t) sz) die (path, 0, "can't read it");
	all [sz] = 0;
	fclose (f);
	for (p = s = all; ; p ++) {
		if (*p == '\n' || *p == 0) {
			int end = (*p == 0);
			if (p > s && p [-1] == '\r') p [-1] = 0;
			*p = 0;
			if (ls->n == cap) {
				cap = cap ? cap * 2 : 256;
				ls->l = realloc (ls->l, cap * sizeof (char *));
			}
			ls->l [ls->n ++] = s;
			if (end) break;
			s = p + 1;
		}
	}
	return 1;
}

int split (char *line, char **w, int max) {
	int n = 0;
	char *p = line;
	while (*p && n < max) {
		while (*p == ' ' || *p == '\t') p ++;
		if (!*p || *p == '#') break;
		if (*p == '"') {
			w [n ++] = p ++;
			while (*p && *p != '"') p ++;
			if (*p) p ++;
		} else {
			w [n ++] = p;
			while (*p && *p != ' ' && *p != '\t') p ++;
		}
		if (*p) *p ++ = 0;
	}
	return n;
}

void path_join (char *out, const char *a, const char *b) {
	size_t n = strlen (a);
	strcpy (out, a);
	if (n && out [n - 1] != '/' && out [n - 1] != '\\') strcat (out, "/");
	strcat (out, b);
}

int num (const char *s, int max) {
	char *e;
	long v;
	if (!s || !*s) return -1;
	if (s [0] == '0' && (s [1] == 'x' || s [1] == 'X')) v = strtol (s + 2, &e, 16);
	else if (s [0] == '$') v = strtol (s + 1, &e, 16);
	else if (s [0] == '\'' && s [1] && s [2] == '\'') return (unsigned char) s [1];
	else v = strtol (s, &e, 10);
	if (*e || v < 0 || v > max) return -1;
	return (int) v;
}

void config_read (Config *c, const char *path) {
	Lines ls;
	int i;
	c->n = 0;
	if (!lines_read (&ls, path)) die (path, 0, "no config.h");
	for (i = 0; i < ls.n; i ++) {
		char *p = ls.l [i], *name, *val, *e;
		while (*p == ' ' || *p == '\t') p ++;
		if (strncmp (p, "#define", 7)) continue;
		p += 7;
		while (*p == ' ' || *p == '\t') p ++;
		name = p;
		while (*p && !isspace ((unsigned char) *p)) p ++;
		if (*p) *p ++ = 0;
		while (*p == ' ' || *p == '\t') p ++;
		val = p;
		if (*val == '"') {
			e = strchr (val + 1, '"');
			if (e) e [1] = 0;
		} else if (*val == '\'') {
			e = strchr (val + 1, '\'');
			if (e) e [1] = 0;
		} else {
			e = strstr (val, "//");
			if (e) *e = 0;
			e = val + strlen (val);
			while (e > val && isspace ((unsigned char) e [-1])) * -- e = 0;
		}
		if (c->n < 256) {
			snprintf (c->d [c->n].name, 64, "%s", name);
			snprintf (c->d [c->n].value, 128, "%s", val);
			c->n ++;
		}
	}
}

const char *config_str (Config *c, const char *name, const char *dflt) {
	int i;
	for (i = 0; i < c->n; i ++) if (!strcmp (c->d [i].name, name)) return c->d [i].value;
	return dflt;
}

int config_int (Config *c, const char *name, int dflt) {
	const char *v = config_str (c, name, 0);
	int n;
	if (!v) return dflt;
	n = num (v, 65535);
	if (n < 0) die ("config.h", 0, "%s: %s is not a number", name, v);
	return n;
}
