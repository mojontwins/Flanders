/*
 * TOTETE Studio - i18n.cxx
 */
#include "i18n.h"
#include "files.h"
#include "lang_builtin.h"
#include <map>
#include <fstream>
#include <sstream>

static std::map<std::string, std::string> table;
static std::string current = "en";

/* flanders: the same program under another name (a present) */
void brand (std::string &s) {
#ifdef BRAND_FLANDERS
	for (size_t i = 0; (i = s.find ("TOTETE", i)) != std::string::npos; ) {
		if (i + 6 < s.size () && s [i + 6] == '_') { i += 6; continue; }   // TOTETE_Z88DK and such
		s.replace (i, 6, "Flanders");
	}
#else
	(void) s;
#endif
}

static void parse (const std::string &text, std::map<std::string, std::string> &t) {
	std::istringstream in (text);
	std::string line;
	while (std::getline (in, line)) {
		if (!line.empty () && line.back () == '\r') line.pop_back ();
		size_t a = line.find_first_not_of (" \t");
		if (a == std::string::npos || line [a] == '#') continue;
		size_t eq = line.find ('=');
		if (eq == std::string::npos) continue;
		std::string k = line.substr (a, eq - a), v = line.substr (eq + 1);
		while (!k.empty () && (k.back () == ' ' || k.back () == '\t')) k.pop_back ();
		size_t b = v.find_first_not_of (" \t");
		v = b == std::string::npos ? "" : v.substr (b);
		/* \n in a text is a new line */
		for (size_t i = 0; (i = v.find ("\\n", i)) != std::string::npos; ) v.replace (i, 2, "\n");
		brand (v);
		t [k] = v;
	}
}

static std::string builtin (const std::string &code) {
	for (int i = 0; LANG_BUILTIN [i].code; i ++)
		if (code == LANG_BUILTIN [i].code) return LANG_BUILTIN [i].text;
	return "";
}

void i18n_load (const std::string &code) {
	table.clear ();
	parse (builtin ("en"), table);              /* English under everything */
	if (code != "en") parse (builtin (code), table);
	for (const std::string &dir : { exe_dir (), exe_dir () + "/lang" }) {
		std::ifstream f (dir + "/" + code + ".txt");
		if (f) { std::stringstream ss; ss << f.rdbuf (); parse (ss.str (), table); break; }
	}
	current = code;
}

const std::string &i18n_code () { return current; }

const char *tr (const char *key) {
	auto it = table.find (key);
	return it == table.end () ? key : it->second.c_str ();
}

std::string trf (const char *key, const std::string &a, const std::string &b) {
	std::string s = tr (key);
	size_t i;
	if ((i = s.find ("%1")) != std::string::npos) s.replace (i, 2, a);
	if ((i = s.find ("%2")) != std::string::npos) s.replace (i, 2, b);
	return s;
}

std::vector<std::pair<std::string, std::string>> i18n_languages () {
	std::vector<std::pair<std::string, std::string>> v;
	for (int i = 0; LANG_BUILTIN [i].code; i ++) {
		std::map<std::string, std::string> t;
		parse (LANG_BUILTIN [i].text, t);
		v.push_back ({ LANG_BUILTIN [i].code, t.count ("language.name") ? t ["language.name"] : LANG_BUILTIN [i].code });
	}
	return v;
}
