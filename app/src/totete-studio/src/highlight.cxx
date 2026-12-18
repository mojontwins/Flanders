/*
 * TOTETE Studio - highlight.cxx
 */
#include "highlight.h"
#include "theme.h"
#include "settings.h"
#include "files.h"
#include <cstring>
#include <cctype>
#include <set>
#include <algorithm>

HlLang hl_lang_for (const std::string &path) {
	std::string b = base_name (path), ext;
	size_t d = b.rfind ('.');
	if (d != std::string::npos) ext = b.substr (d);
	if (ext == ".c" || ext == ".h") return HL_C;
	if (b == "script.txt") return HL_SCRIPT;
	if (ext == ".txt" || ext == ".def") return HL_DATA;
	return HL_PLAIN;
}

static const char *C_WORDS [] = {
	"auto", "break", "case", "char", "const", "continue", "default", "do", "else", "enum", "extern",
	"for", "goto", "if", "int", "long", "register", "return", "short", "signed", "sizeof", "static",
	"struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while", "uint", "__FASTCALL__", 0 };
static const char *Z80_OPS [] = {
	"adc", "add", "and", "bit", "call", "ccf", "cp", "cpd", "cpdr", "cpi", "cpir", "cpl", "daa", "dec", "di",
	"djnz", "ei", "ex", "exx", "halt", "im", "in", "inc", "ind", "indr", "ini", "inir", "jp", "jr", "ld", "ldd",
	"lddr", "ldi", "ldir", "neg", "nop", "or", "otdr", "otir", "out", "outd", "outi", "pop", "push", "res",
	"ret", "reti", "retn", "rl", "rla", "rlc", "rlca", "rld", "rr", "rra", "rrc", "rrca", "rrd", "rst", "sbc",
	"scf", "set", "sla", "sll", "sra", "srl", "sub", "xor",
	"defb", "defw", "defs", "defm", "LIB", "XREF", "XDEF", "org", "equ", 0 };
static const char *Z80_REGS [] = {
	"a", "b", "c", "d", "e", "h", "l", "af", "bc", "de", "hl", "ix", "iy", "sp", "i", "r", "ixh", "ixl",
	"iyh", "iyl", "nz", "z", "nc", "po", "pe", "p", "m", 0 };
static const char *SC_WORDS [] = {
	"ENTERING", "GAME", "ANY", "SCREEN", "PRESS", "FIRE", "AT", "PLAYER", "HIT", "ON", "EVERY", "FRAME",
	"SUB", "END", "IF", "THEN", "ALIAS", "TRUE", "IN_X", "IN_Y", "FALLING", "NOT_FALLING", "STILL",
	"DRAW", "TEXT", "WARP", "TO", "SOUND", "SHOW", "PAUSE", "WIN", "OVER", "BREAK", "OVERRIDE", "CALL",
	"HAS", "HASNT", "SLOTS", "BIT", "SET", "RESET", "OFF", "FREE", "NOT", "ADD", "REMOVE", "ITEM", "DIE", "RESPAWN", "STORY", "EXTERN",
	"char", "rect", "pattern", "zigzag", 0 };
static const char *SC_VARS [] = { "NPANT", "PANT", "PX", "PY", "LIFE", "EN_T", "EN_X", "EN_Y", "HDR1", "RAIN", "SLOT", "EN_I", 0 };

static bool in (const char *const *list, const char *w, int n, bool nocase = false) {
	for (int i = 0; list [i]; i ++) {
		if ((int) strlen (list [i]) != n) continue;
		if (nocase ? !strncasecmp (list [i], w, n) : !strncmp (list [i], w, n)) return true;
	}
	return false;
}

static bool idc (char c) { return isalnum ((unsigned char) c) || c == '_'; }

/* a number at t [i]: decimal, 0x.., $.., 'c'; its length (0: none) */
static int number_at (const char *t, int i, int len) {
	int j = i;
	if (t [j] == '$' && j + 1 < len && isxdigit ((unsigned char) t [j + 1])) { j ++; while (j < len && isxdigit ((unsigned char) t [j])) j ++; return j - i; }
	if (!isdigit ((unsigned char) t [j])) return 0;
	if (t [j] == '0' && j + 1 < len && (t [j + 1] == 'x' || t [j + 1] == 'X')) { j += 2; while (j < len && isxdigit ((unsigned char) t [j])) j ++; return j - i; }
	while (j < len && (isalnum ((unsigned char) t [j]))) j ++;
	return j - i;
}

static void style_c (const char *t, int len, char *s) {
	bool asm_block = false;
	int i = 0;
	bool comment = false;
	while (i < len) {
		/* a line at a time */
		int e = i;
		while (e < len && t [e] != '\n') e ++;
		int a = i;
		while (a < e && (t [a] == ' ' || t [a] == '\t')) a ++;
		bool pre = !comment && a < e && t [a] == '#';
		int dir_end = a;
		if (pre) {
			int w = a + 1;
			while (w < e && isalpha ((unsigned char) t [w])) w ++;
			std::string dir (t + a + 1, w - a - 1);
			if (dir == "asm") asm_block = true;
			if (dir == "endasm") asm_block = false;
			dir_end = w;
		}
		bool first_word = true;
		for (int k = i; k < e; ) {
			if (comment) {
				s [k] = ST_COMMENT;
				if (t [k] == '*' && k + 1 < e && t [k + 1] == '/') { s [k + 1] = ST_COMMENT; k += 2; comment = false; }
				else k ++;
				continue;
			}
			char c = t [k];
			if (c == '/' && k + 1 < e && t [k + 1] == '*') { comment = true; s [k] = s [k + 1] = ST_COMMENT; k += 2; continue; }
			if ((c == '/' && k + 1 < e && t [k + 1] == '/') || (asm_block && !pre && c == ';')) {
				for (; k < e; k ++) s [k] = ST_COMMENT;
				break;
			}
			if (pre && k < dir_end) { s [k ++] = ST_PREPROC; continue; }
			if (c == '"' || c == '\'') {
				int j = k + 1;
				while (j < e && t [j] != c) { if (t [j] == '\\') j ++; j ++; }
				if (j < e) j ++;
				for (; k < j && k < e; k ++) s [k] = ST_STRING;
				continue;
			}
			int n = number_at (t, k, e);
			if (n && (k == 0 || !idc (t [k - 1]))) { for (int j = 0; j < n; j ++) s [k + j] = ST_NUMBER; k += n; continue; }
			if (asm_block && c == '.' && first_word && k + 1 < e && idc (t [k + 1])) {
				int j = k + 1;
				while (j < e && idc (t [j])) j ++;
				for (; k < j; k ++) s [k] = ST_LABEL;
				first_word = false;
				continue;
			}
			if (idc (c)) {
				int j = k;
				while (j < e && idc (t [j])) j ++;
				char st = ST_PLAIN;
				if (asm_block) {
					if (in (Z80_OPS, t + k, j - k, true)) st = ST_ASM;
					else if (in (Z80_REGS, t + k, j - k, true)) st = ST_REGISTER;
				} else if (!pre && in (C_WORDS, t + k, j - k)) st = ST_KEYWORD;
				for (; k < j; k ++) s [k] = st;
				first_word = false;
				continue;
			}
			s [k ++] = ST_PLAIN;
		}
		if (e < len) s [e] = ST_PLAIN;
		i = e + 1;
	}
}

static void style_script (const char *t, int len, char *s) {
	for (int k = 0; k < len; ) {
		char c = t [k];
		if (c == '#' || (c == '/' && k + 1 < len && t [k + 1] == '/')) {
			while (k < len && t [k] != '\n') s [k ++] = ST_COMMENT;
			continue;
		}
		if (c == '"') {
			int j = k + 1;
			while (j < len && t [j] != '"' && t [j] != '\n') j ++;
			if (j < len && t [j] == '"') j ++;
			for (; k < j; k ++) s [k] = ST_STRING;
			continue;
		}
		if (c == '$' || c == '%' || c == '&') {
			int j = k;
			while (j < len && (t [j] == '$' || t [j] == '%' || t [j] == '&')) j ++;
			while (j < len && idc (t [j])) j ++;
			for (; k < j; k ++) s [k] = ST_REGISTER;
			continue;
		}
		int n = number_at (t, k, len);
		if (n && (k == 0 || !idc (t [k - 1]))) { for (int j = 0; j < n; j ++) s [k + j] = ST_NUMBER; k += n; continue; }
		if (idc (c)) {
			int j = k;
			while (j < len && idc (t [j])) j ++;
			char st = in (SC_WORDS, t + k, j - k, true) ? ST_KEYWORD : in (SC_VARS, t + k, j - k, true) ? ST_LABEL : ST_PLAIN;
			for (; k < j; k ++) s [k] = st;
			continue;
		}
		s [k ++] = ST_PLAIN;
	}
}

static void style_data (const char *t, int len, char *s) {
	bool line_start = true;
	for (int k = 0; k < len; ) {
		char c = t [k];
		if (c == '\n') { s [k ++] = ST_PLAIN; line_start = true; continue; }
		if (c == '#') { while (k < len && t [k] != '\n') s [k ++] = ST_COMMENT; continue; }
		if (c == '"' || c == '\'') {
			int j = k + 1;
			while (j < len && t [j] != c && t [j] != '\n') j ++;
			if (j < len && t [j] == c) j ++;
			for (; k < j; k ++) s [k] = ST_STRING;
			line_start = false;
			continue;
		}
		if (c == '[' && line_start) { while (k < len && t [k] != '\n') s [k ++] = ST_PREPROC; continue; }
		int n = number_at (t, k, len);
		if (n && (k == 0 || !idc (t [k - 1]))) { for (int j = 0; j < n; j ++) s [k + j] = ST_NUMBER; k += n; line_start = false; continue; }
		if (idc (c) || c == '-') {
			int j = k;
			while (j < len && (idc (t [j]) || t [j] == '-' || t [j] == '=' || t [j] == '.')) j ++;
			char st = line_start ? ST_KEYWORD : ST_PLAIN;
			for (; k < j; k ++) s [k] = st;
			line_start = false;
			continue;
		}
		if (c != ' ' && c != '\t') line_start = false;
		s [k ++] = ST_PLAIN;
	}
}

void hl_style (HlLang lang, const char *text, int len, char *style) {
	memset (style, ST_PLAIN, len);
	if (lang == HL_C) style_c (text, len, style);
	else if (lang == HL_SCRIPT) style_script (text, len, style);
	else if (lang == HL_DATA) style_data (text, len, style);
}

static Fl_Text_Display::Style_Table_Entry table [ST_COUNT];

Fl_Text_Display::Style_Table_Entry *hl_table () { return table; }

void hl_table_update () {
	const Theme &T = theme ();
	int sz = settings ().font_size;
	Fl_Color col [ST_COUNT] = { T.text_fg, T.syn_comment, T.syn_keyword, T.syn_string, T.syn_number,
		T.syn_preproc, T.syn_asm, T.syn_label, T.syn_preproc, T.text_fg, T.text_fg };
	for (int i = 0; i < ST_COUNT; i ++) {
		table [i].color = col [i];
		table [i].font = (i == ST_KEYWORD - 'A' || i == ST_LABEL - 'A') ? editor_font_bold () : editor_font ();
		table [i].size = sz;
		table [i].attr = 0;
		table [i].bgcolor = 0;
	}
	/* error lines and search hits: a background */
	table [ST_ERROR - 'A'].attr = Fl_Text_Display::ATTR_BGCOLOR_EXT;
	table [ST_ERROR - 'A'].bgcolor = T.dark ? fl_rgb_color (90, 30, 30) : fl_rgb_color (255, 205, 200);
	table [ST_FOUND - 'A'].attr = Fl_Text_Display::ATTR_BGCOLOR;
	table [ST_FOUND - 'A'].bgcolor = T.dark ? fl_rgb_color (110, 90, 20) : fl_rgb_color (255, 235, 140);
}

const std::vector<std::string> &hl_keywords (HlLang lang) {
	static std::vector<std::string> c, sc, none;
	if (c.empty ()) {
		for (int i = 0; C_WORDS [i]; i ++) c.push_back (C_WORDS [i]);
		for (int i = 0; Z80_OPS [i]; i ++) c.push_back (Z80_OPS [i]);
		for (int i = 0; SC_WORDS [i]; i ++) sc.push_back (SC_WORDS [i]);
		for (int i = 0; SC_VARS [i]; i ++) sc.push_back (SC_VARS [i]);
	}
	return lang == HL_C ? c : lang == HL_SCRIPT ? sc : none;
}
