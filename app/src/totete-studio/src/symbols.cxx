/*
 * TOTETE Studio - symbols.cxx
 */
#include "symbols.h"
#include "files.h"
#include <regex>
#include <set>
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

ProjectIndex &project_index () { static ProjectIndex p; return p; }

static void scan_c (const std::string &path, std::vector<Symbol> &out) {
	static const std::regex fn ("^(?:static\\s+|extern\\s+)?(?:unsigned\\s+|signed\\s+)?(?:void|char|int|long|uint|struct\\s+\\w+)\\s*\\**\\s*(?:__FASTCALL__\\s+)?(\\w+)\\s*\\(");
	static const std::regex var ("^(?:static\\s+|extern\\s+)?(?:unsigned\\s+|signed\\s+)?(?:char|int|long|uint|struct\\s+\\w+)\\s*\\**\\s*(\\w+)\\s*(?:\\[|=|;|,)");
	static const std::regex more (",\\s*\\**\\s*(\\w+)\\s*(?:\\[[^\\]]*\\])?");
	static const std::regex def ("^\\s*#\\s*define\\s+(\\w+)");
	static const std::regex label ("^\\s*\\.(\\w+)");
	int n = 0;
	bool in_asm = false;
	for (const std::string &l : read_lines (path)) {
		n ++;
		std::smatch m;
		if (l.find ("#asm") != std::string::npos) in_asm = true;
		if (l.find ("#endasm") != std::string::npos) in_asm = false;
		if (std::regex_search (l, m, def)) { out.push_back ({ m [1], path, "define", n }); continue; }
		if (in_asm) {
			if (std::regex_search (l, m, label)) {
				std::string s = m [1];
				out.push_back ({ s, path, "label", n });
				/* ._name is C's name */
				if (s.size () > 1 && s [0] == '_') out.push_back ({ s.substr (1), path, "label", n });
			}
			continue;
		}
		if (std::regex_search (l, m, fn)) {
			/* a definition: its line (or the next) opens a body */
			if (l.find (';') == std::string::npos) out.push_back ({ m [1], path, "function", n });
			continue;
		}
		if (std::regex_search (l, m, var)) {
			out.push_back ({ m [1], path, "variable", n });
			std::string rest = m.suffix ();
			for (std::sregex_iterator it (rest.begin (), rest.end (), more), end; it != end; ++ it)
				out.push_back ({ (*it) [1], path, "variable", n });
		}
	}
}

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::string s;
	for (char c : l.substr (0, l.find ('#'))) {
		if (c == ' ' || c == '\t' || c == ',' || c == '=') { if (!s.empty ()) w.push_back (s); s.clear (); }
		else s += c;
	}
	if (!s.empty ()) w.push_back (s);
	return w;
}

void ProjectIndex::scan (const std::string &dir, const std::string &engine) {
	syms.clear ();
	files_.clear ();
	std::error_code e;
	auto c_files = [&] (const std::string &d, bool recurse) {
		if (!dir_exists (d)) return;
		std::vector<std::string> v;
		if (recurse) {
			for (auto it = fs::recursive_directory_iterator (d, e); it != fs::recursive_directory_iterator (); it.increment (e))
				if (it->is_regular_file ()) v.push_back (it->path ().string ());
		} else for (auto &it : fs::directory_iterator (d, e)) if (it.is_regular_file ()) v.push_back (it.path ().string ());
		std::sort (v.begin (), v.end ());
		for (const std::string &f : v) {
			std::string ext = fs::path (f).extension ().string ();
			if (ext == ".c" || ext == ".h") { scan_c (f, syms); files_.push_back (f); }
			else if (ext == ".txt" || ext == ".def") files_.push_back (f);
		}
	};
	c_files (dir, false);
	c_files (engine, true);
	c_files (join (dir, "build"), false);
	/* the script */
	std::string sc = join (dir, "gfx/script.txt");
	int n = 0;
	for (const std::string &l : read_lines (sc)) {
		n ++;
		auto w = words (l);
		if (w.size () >= 2 && w [0] == "SUB") syms.push_back ({ w [1], sc, "sub", n });
		if (w.size () >= 2 && w [0] == "ALIAS") syms.push_back ({ w [1], sc, "alias", n });
	}
	/* rooms, effects */
	std::string mp = join (dir, "gfx/map.txt");
	n = 0;
	for (const std::string &l : read_lines (mp)) {
		n ++;
		auto w = words (l);
		if (w.size () >= 2 && w [0] == "room") syms.push_back ({ isdigit ((unsigned char) w [1][0]) && w.size () > 2 ? w [2] : w [1], mp, "room", n });
	}
	std::string sf = join (dir, "sound/sfx.txt");
	n = 0;
	for (const std::string &l : read_lines (sf)) {
		n ++;
		auto w = words (l);
		if (w.size () >= 2 && w [0] == "sfx") syms.push_back ({ w [1], sf, "sfx", n });
	}
	for (const char *f : { "gfx/script.txt", "gfx/map.txt", "gfx/rooms.txt", "gfx/sprites.txt", "sound/sfx.txt", "sound/title.txt" })
		if (file_exists (join (dir, f))) files_.push_back (join (dir, f));
}

std::vector<const Symbol *> ProjectIndex::find (const std::string &name) const {
	std::vector<const Symbol *> v;
	std::string alt = name.size () > 1 && name [0] == '_' ? name.substr (1) : "";
	/* SFX_JUMP is the effect JUMP too */
	std::string sfx = name.rfind ("SFX_", 0) == 0 ? name.substr (4) : "";
	for (const Symbol &s : syms)
		if (s.name == name || (!alt.empty () && s.name == alt) || (!sfx.empty () && s.kind == "sfx" && s.name == sfx)) v.push_back (&s);
	/* the game's own files first, then the rest; functions before declarations */
	std::stable_sort (v.begin (), v.end (), [] (const Symbol *a, const Symbol *b) {
		bool ab = a->file.find ("/build/") != std::string::npos, bb = b->file.find ("/build/") != std::string::npos;
		return ab < bb;
	});
	return v;
}

std::vector<std::string> ProjectIndex::complete (const std::string &prefix) const {
	std::set<std::string> s;
	for (const Symbol &y : syms) if (y.name.size () > prefix.size () && y.name.compare (0, prefix.size (), prefix) == 0) s.insert (y.name);
	return std::vector<std::string> (s.begin (), s.end ());
}
