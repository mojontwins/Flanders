/*
 * TOTETE Studio - tileprops.cxx
 * gfx/tiles.txt (see tileprops.h; the build reads it in tools/conv.c).
 */
#include "tileprops.h"
#include "files.h"
#include <sstream>
#include <cctype>
#include <cstdlib>

std::vector<int> TileProps::parse_list (const std::string &s) {
	std::vector<int> v;
	std::string n;
	for (size_t i = 0; i <= s.size (); i ++) {
		char c = i < s.size () ? s [i] : ' ';
		if (isdigit ((unsigned char) c)) n += c;
		else if (!n.empty ()) {
			int t = atoi (n.c_str ());
			if (t > 0 && t < 255) v.push_back (t);
			n.clear ();
		}
	}
	return v;
}

std::string TileProps::list_text (const std::vector<int> &v) {
	std::string s;
	for (int t : v) { if (!s.empty ()) s += ' '; s += std::to_string (t); }
	return s;
}

bool TileProps::load (const std::string &path) {
	for (int t = 0; t < 256; t ++) { kind [t] = NONE; crumble [t].clear (); anim [t].clear (); }
	keep.clear ();
	header.clear ();
	if (!file_exists (path)) return false;
	bool top = true;
	for (const std::string &l : read_lines (path)) {
		std::string s = l;
		size_t h = s.find ('#');
		std::string body = h == std::string::npos ? s : s.substr (0, h);
		std::istringstream in (body);
		std::vector<std::string> w;
		std::string x;
		while (in >> x) w.push_back (x);
		if (w.empty ()) {
			if (top && h != std::string::npos) header.push_back (l);
			continue;
		}
		top = false;
		std::vector<int> nums;
		for (size_t i = 1; i < w.size (); i ++) {
			int t = atoi (w [i].c_str ());
			if (w [0] != "keep" && (t <= 0 || t >= 255)) continue;
			nums.push_back (t);
		}
		if (w [0] == "keep") { for (size_t i = 1; i < w.size (); i ++) keep.push_back (w [i]); }
		else if (w [0] == "conveyor_left") { for (int t : nums) kind [t] = CONV_LEFT; }
		else if (w [0] == "conveyor_right") { for (int t : nums) kind [t] = CONV_RIGHT; }
		else if (w [0] == "crumble" && !nums.empty ()) { kind [nums [0]] = CRUMBLE; crumble [nums [0]].assign (nums.begin () + 1, nums.end ()); }
		else if (w [0] == "push" && !nums.empty () && nums [0] < 252) kind [nums [0]] = PUSH;
		else if (w [0] == "anim" && nums.size () > 1) anim [nums [0]].assign (nums.begin () + 1, nums.end ());
	}
	return true;
}

int TileProps::push_part (int t) const {
	for (int i = 0; i < 4; i ++) if (t - i > 0 && kind [t - i] == PUSH) return i;
	return -1;
}

bool TileProps::save (const std::string &path) const {
	std::string o;
	if (header.empty ())
		o = "# What some tiles do (TOTETE gfx/tiles.txt): conveyor_left / conveyor_right TILE...,\n"
		    "# crumble TILE FRAME... (gives way under your feet), anim TILE FRAME..., keep TILE.\n";
	else for (auto &h : header) o += h + "\n";
	o += "\n";
	for (int k : { CONV_LEFT, CONV_RIGHT }) {
		std::string l;
		for (int t = 1; t < 255; t ++) if (kind [t] == k) l += " " + std::to_string (t);
		if (!l.empty ()) o += std::string (k == CONV_LEFT ? "conveyor_left" : "conveyor_right") + l + "\n";
	}
	for (int t = 1; t < 255; t ++)
		if (kind [t] == CRUMBLE) o += "crumble " + std::to_string (t) + (crumble [t].empty () ? "" : " " + list_text (crumble [t])) + "\n";
	for (int t = 1; t < 252; t ++)
		if (kind [t] == PUSH) { o += "push " + std::to_string (t) + "\n"; break; }
	for (int t = 1; t < 255; t ++)
		if (!anim [t].empty ()) o += "anim " + std::to_string (t) + " " + list_text (anim [t]) + "\n";
	if (!keep.empty ()) {
		o += "keep";
		for (auto &k : keep) o += " " + k;
		o += "\n";
	}
	return write_file (path, o);
}
