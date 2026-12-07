/*
 * TOTETE tools - configdef.c
 * engine/config.def: the options a game's config.h may set (see the file
 * for its format). The build checks config.h's values against it, gives
 * the tools the defaults of the options config.h leaves out, and writes
 * build/config_def.h with them for the engine.
 */
#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static const char *TYPES [] = { "number", "bool", "choice", "key", "string", "ink", "colour", "attr", 0 };

/* the next word of s: a bare word, or key="value" with \" inside;
   returns 0 at the end. Writes the word (quotes removed) to o. */
static int word (char **s, char *o, int n) {
	char *p = *s;
	int k = 0;
	while (*p == ' ' || *p == '\t') p ++;
	if (!*p || *p == '#') return 0;
	while (*p && *p != ' ' && *p != '\t') {
		if (*p == '"') {
			p ++;
			while (*p && *p != '"') {
				if (*p == '\\' && p [1]) p ++;
				if (k < n - 1) o [k ++] = *p;
				p ++;
			}
			if (*p == '"') p ++;
		} else if (*p == '\'' && p [1] && p [2] == '\'') {
			if (k < n - 3) { o [k ++] = p [0]; o [k ++] = p [1]; o [k ++] = p [2]; }
			p += 3;
		} else {
			if (k < n - 1) o [k ++] = *p;
			p ++;
		}
	}
	o [k] = 0;
	*s = p;
	return 1;
}

void cfgdef_read (Project *p) {
	char path [1100], section [64] = "";
	Lines ls;
	int i;
	p->nopts = 0;
	path_join (path, p->engine, "config.def");
	if (!lines_read (&ls, path)) die (path, 0, "missing (the engine's list of options)");
	for (i = 0; i < ls.n; i ++) {
		char *s = ls.l [i], w [512];
		CfgOpt *o;
		int t;
		while (*s == ' ' || *s == '\t') s ++;
		if (!*s || *s == '#') continue;
		if (*s == '[') {
			char *e = strchr (s, ']');
			if (!e) die (path, i + 1, "[Section] without its ]");
			*e = 0;
			snprintf (section, sizeof section, "%s", s + 1);
			continue;
		}
		if (p->nopts == MAX_OPTS) die (path, i + 1, "too many options");
		o = &p->opt [p->nopts ++];
		memset (o, 0, sizeof (CfgOpt));
		snprintf (o->section, sizeof o->section, "%s", section);
		o->line = i + 1;
		word (&s, o->name, sizeof o->name);
		if (!word (&s, w, sizeof w)) die (path, i + 1, "%s: its type?", o->name);
		for (t = 0; TYPES [t]; t ++) if (!strcmp (TYPES [t], w)) break;
		if (!TYPES [t]) die (path, i + 1, "%s: unknown type %s", o->name, w);
		o->type = t;
		o->min = 0; o->max = 255;
		if (t == OPT_BOOL) o->max = 1;
		if (t == OPT_INK) o->max = 127;
		if (t == OPT_COLOUR) o->max = 7;
		o->has_default = 0;
		while (word (&s, w, sizeof w)) {
			char *v = strchr (w, '=');
			if (!v) die (path, i + 1, "%s: %s should be key=value", o->name, w);
			*v ++ = 0;
			if (!strcmp (w, "default")) { snprintf (o->def, sizeof o->def, "%s", v); o->has_default = 1; }
			else if (!strcmp (w, "min")) o->min = atoi (v);
			else if (!strcmp (w, "max")) o->max = atoi (v);
			else if (!strcmp (w, "values")) snprintf (o->values, sizeof o->values, "%s", v);
			else if (!strcmp (w, "label")) snprintf (o->label, sizeof o->label, "%s", v);
			else if (!strcmp (w, "help")) snprintf (o->help, sizeof o->help, "%s", v);
			else if (!strcmp (w, "if")) snprintf (o->cond, sizeof o->cond, "%s", v);
			else if (!strcmp (w, "none")) o->none = atoi (v);
			else if (!strcmp (w, "only")) ;                 /* zx or cpc: for editors */
			else if (!strncmp (w, "label_", 6) || !strncmp (w, "help_", 5) || !strncmp (w, "values_", 7)) ;   /* other languages: for editors */
			else die (path, i + 1, "%s: unknown key %s", o->name, w);
		}
		if (!o->has_default) die (path, i + 1, "%s: default= missing", o->name);
		if (t == OPT_CHOICE && !o->values [0]) die (path, i + 1, "%s: values= missing", o->name);
	}
}

/* is v one of the choice's values ("1:Label|2:Label")? */
static int in_choice (const CfgOpt *o, int v) {
	const char *s = o->values;
	while (*s) {
		if (atoi (s) == v) return 1;
		s = strchr (s, '|');
		if (!s) break;
		s ++;
	}
	return 0;
}

/* config.h checked: values of the right kind, in range; then the defaults
   of the options it leaves out added to p->cfg */
void cfgdef_check (Project *p) {
	int i, j;
	for (i = 0; i < p->nopts; i ++) {
		CfgOpt *o = &p->opt [i];
		const char *v = 0;
		int n;
		for (j = 0; j < p->cfg.n; j ++) if (!strcmp (p->cfg.d [j].name, o->name)) v = p->cfg.d [j].value;
		if (!v) continue;
		if (o->type == OPT_STRING) {
			int len = (int) strlen (v);
			if (len < 2 || v [0] != '"' || v [len - 1] != '"') die ("config.h", 0, "%s: a \"string\"", o->name);
			if (o->max && len - 2 > o->max) die ("config.h", 0, "%s: %d characters at most", o->name, o->max);
			continue;
		}
		if (o->type == OPT_KEY) {
			if (v [0] == '\'' && v [1] && v [2] == '\'') continue;
			if (o->none && !strcmp (v, "0")) continue;
			die ("config.h", 0, "%s: a key in single quotes ('o')%s", o->name, o->none ? ", or 0 for none" : "");
		}
		if (v [0] == '-' && o->min < 0) {        /* negative numbers where allowed */
			n = num (v + 1, 65535);
			if (n < 0) die ("config.h", 0, "%s: %s is not a number", o->name, v);
			n = -n;
		} else n = num (v, 65535);
		if (n < 0 && !(v [0] == '-' && o->min < 0)) die ("config.h", 0, "%s: %s is not a number", o->name, v);
		if (o->type == OPT_CHOICE) {
			if (!in_choice (o, n)) die ("config.h", 0, "%s: %d is not one of its values (%s)", o->name, n, o->values);
		} else if (o->type == OPT_INK) {
			if ((n & ~0x47) != 0) die ("config.h", 0, "%s: an ink 0-7, + 64 for BRIGHT", o->name);
		} else if (n < o->min || n > o->max)
			die ("config.h", 0, "%s: %d, but it goes from %d to %d", o->name, n, o->min, o->max);
	}
	for (i = 0; i < p->nopts; i ++) {
		CfgOpt *o = &p->opt [i];
		for (j = 0; j < p->cfg.n; j ++) if (!strcmp (p->cfg.d [j].name, o->name)) break;
		if (j < p->cfg.n) continue;
		if (p->cfg.n == 256) die ("config.h", 0, "too many defines");
		snprintf (p->cfg.d [p->cfg.n].name, 64, "%s", o->name);
		snprintf (p->cfg.d [p->cfg.n].value, 128, "%s", o->def);
		p->cfg.n ++;
	}
}

/* build/config_def.h: the defaults, for the options config.h leaves out */
void cfgdef_write (Project *p) {
	char path [1100];
	FILE *f;
	int i;
	path_join (path, p->build, "config_def.h");
	f = fopen (path, "w");
	if (!f) die (path, 0, "can't write it");
	fprintf (f, "/* Made by totete from engine/config.def. Do not edit. */\n\n");
	for (i = 0; i < p->nopts; i ++)
		fprintf (f, "#ifndef %s\n\t#define %s %s\n#endif\n", p->opt [i].name, p->opt [i].name, p->opt [i].def);
	fclose (f);
}
