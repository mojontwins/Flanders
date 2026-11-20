/*
 * TOTETE Studio - mapfile.cxx
 */
#include "mapfile.h"
#include "files.h"
#include <sstream>
#include <map>
#include <set>
#include <deque>
#include <cstdlib>
#include <array>

int opposite (int s) { return s == EX_L ? EX_R : s == EX_R ? EX_L : s == EX_U ? EX_D : EX_U; }

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::istringstream in (l.substr (0, l.find ('#')));
	std::string s;
	while (in >> s) w.push_back (s);
	return w;
}

bool MapFile::load (const std::string &p) {
	path = p;
	rooms.clear (); head.clear (); start.clear (); error.clear ();
	std::vector<std::array<std::string, 4>> exn;
	for (const std::string &l : read_lines (p)) {
		auto w = words (l);
		if (!w.empty () && w [0] == "start" && w.size () >= 4) {
			start = w [1]; start_x = atoi (w [2].c_str ()); start_y = atoi (w [3].c_str ());
			continue;
		}
		if (!w.empty () && w [0] == "room") {
			size_t a = 1;
			if (w.size () > 1 && isdigit ((unsigned char) w [1][0])) a = 2;
			if (w.size () < a + 5) { error = "map.txt: " + l; continue; }
			MapRoom r;
			r.name = w [a];
			std::array<std::string, 4> e;
			for (int j = 0; j < 4; j ++) e [j] = w [a + 1 + j];
			for (size_t j = a + 5; j < w.size (); j ++) {
				if (w [j] == "fly") r.fly = true;
				else if (w [j] == "uses" && j + 1 < w.size ()) r.design = w [++ j];
				else if (w [j] == "at" && j + 2 < w.size ()) { r.gx = atoi (w [j + 1].c_str ()); r.gy = atoi (w [j + 2].c_str ()); r.has_pos = true; j += 2; }
			}
			if (r.design == r.name) r.design.clear ();
			rooms.push_back (r);
			exn.push_back (e);
			continue;
		}
		if (rooms.empty ()) head.push_back (l);
		else rooms.back ().lines.push_back (l);
	}
	for (size_t i = 0; i < rooms.size (); i ++)
		for (int j = 0; j < 4; j ++) rooms [i].ex [j] = exn [i][j] == "-" ? -1 : find (exn [i][j]);
	/* the blank lines at the end of a room's block go before the next room line on writing */
	return true;
}

int MapFile::find (const std::string &n) const {
	for (size_t i = 0; i < rooms.size (); i ++) if (rooms [i].name == n) return (int) i;
	return -1;
}

bool MapFile::save () const {
	std::string t;
	size_t n = head.size ();
	while (n && head [n - 1].find_first_not_of (" \t") == std::string::npos) n --;
	for (size_t i = 0; i < n; i ++) t += head [i] + "\n";
	if (n) t += "\n";
	if (!start.empty ()) t += "start " + start + " " + std::to_string (start_x) + " " + std::to_string (start_y) + "\n\n";
	for (size_t i = 0; i < rooms.size (); i ++) {
		const MapRoom &r = rooms [i];
		std::string l = "room " + std::to_string (i) + " " + r.name;
		for (int j = 0; j < 4; j ++) l += " " + (r.ex [j] < 0 ? std::string ("-") : rooms [r.ex [j]].name);
		if (r.fly) l += " fly";
		if (!r.design.empty () && r.design != r.name) l += " uses " + r.design;
		if (r.has_pos) l += " at " + std::to_string (r.gx) + " " + std::to_string (r.gy);
		t += l + "\n";
		for (auto &b : r.lines) t += b + "\n";
		if (r.lines.empty () || !r.lines.back ().empty ()) if (i + 1 < rooms.size ()) t += "\n";
	}
	return write_file (path, t);
}

void MapFile::remove (int i) {
	if (i < 0 || i >= (int) rooms.size ()) return;
	if (start == rooms [i].name) start = rooms.size () > 1 ? rooms [i == 0 ? 1 : 0].name : "";
	rooms.erase (rooms.begin () + i);
	for (auto &r : rooms)
		for (int j = 0; j < 4; j ++) {
			if (r.ex [j] == i) r.ex [j] = -1;
			else if (r.ex [j] > i) r.ex [j] --;
		}
}

std::string MapFile::new_name (const std::string &base) const {
	for (int n = (int) rooms.size (); ; n ++) {
		char b [80];
		snprintf (b, sizeof b, "%s_%02d", base.c_str (), n);
		if (find (b) < 0) return b;
	}
}

/* rooms without a place: a grid step (160 x 120) from a placed room
   through its exits, else in a row under the rest */
void MapFile::layout_missing () {
	const int SX = 176, SY = 136;
	std::set<std::pair<int, int>> used;
	for (auto &r : rooms) if (r.has_pos) used.insert ({ r.gx, r.gy });
	bool any = false;
	for (auto &r : rooms) if (r.has_pos) any = true;
	int si = find (start);
	if (!any && !rooms.empty ()) {
		MapRoom &f = rooms [si >= 0 ? si : 0];
		f.gx = 40; f.gy = 40; f.has_pos = true;
		used.insert ({ f.gx, f.gy });
	}
	bool changed = true;
	while (changed) {
		changed = false;
		for (size_t i = 0; i < rooms.size (); i ++) {
			if (!rooms [i].has_pos) continue;
			static const int dx [4] = { -1, 1, 0, 0 }, dy [4] = { 0, 0, -1, 1 };
			for (int j = 0; j < 4; j ++) {
				int k = rooms [i].ex [j];
				if (k < 0 || rooms [k].has_pos) continue;
				int x = rooms [i].gx + dx [j] * SX, y = rooms [i].gy + dy [j] * SY;
				while (used.count ({ x, y })) y += SY;
				rooms [k].gx = x; rooms [k].gy = y; rooms [k].has_pos = true;
				used.insert ({ x, y });
				changed = true;
			}
		}
	}
	int maxy = 40;
	for (auto &r : rooms) if (r.has_pos && r.gy > maxy) maxy = r.gy;
	int x = 40;
	for (auto &r : rooms) if (!r.has_pos) { r.gx = x; r.gy = maxy + SY; r.has_pos = true; x += SX; }
}
