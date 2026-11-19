/*
 * TOTETE Studio - rooms.cxx
 */
#include "rooms.h"
#include "files.h"
#include <FL/Fl_PNG_Image.H>
#include <sstream>
#include <cstring>
#include <cstdlib>

void zx_colour (int i, unsigned char &r, unsigned char &g, unsigned char &b) {
	int v = (i & 8) ? 255 : 215;
	r = (i & 2) ? v : 0;
	g = (i & 4) ? v : 0;
	b = (i & 1) ? v : 0;
}

bool RoomSet::load_tiles (const std::string &png) {
	tiles_path = png;
	tiles.assign (256 * 8, 0);
	Fl_PNG_Image img (png.c_str ());
	if (img.fail () || img.w () < 256 || img.h () < 64 || !img.data () || !img.data () [0]) return false;
	const unsigned char *d = (const unsigned char *) img.data () [0];
	int depth = img.d (), ld = img.ld () ? img.ld () : img.w () * depth;
	for (int t = 0; t < 256; t ++)
		for (int y = 0; y < 8; y ++) {
			int b = 0;
			for (int x = 0; x < 8; x ++) {
				const unsigned char *p = d + ((t / 32) * 8 + y) * ld + ((t % 32) * 8 + x) * depth;
				int lum = depth >= 3 ? (p [0] + p [1] + p [2]) / 3 : p [0];
				bool opaque = depth == 4 ? p [3] > 127 : depth == 2 ? p [1] > 127 : true;
				if (opaque && lum > 127) b |= 128 >> x;
			}
			tiles [t * 8 + y] = (unsigned char) b;
		}
	return true;
}

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::istringstream in (l.substr (0, l.find ('#')));
	std::string s;
	while (in >> s) w.push_back (s);
	return w;
}

bool RoomSet::load (const std::string &rt, const std::string &png) {
	path = rt;
	rooms.clear ();
	head.clear ();
	load_tiles (png);
	RoomDesign *cur = 0;
	bool any = false;
	for (const std::string &l : read_lines (rt)) {
		auto w = words (l);
		if (!w.empty () && w [0] == "room") {
			rooms.push_back (RoomDesign ());
			cur = &rooms.back ();
			size_t a = l.find ("room") + 4;
			std::string n = l.substr (a);
			size_t h = n.find ('#');
			if (h != std::string::npos) n = n.substr (0, h);
			while (!n.empty () && (n [0] == ' ' || n [0] == '\t')) n.erase (0, 1);
			while (!n.empty () && isspace ((unsigned char) n.back ())) n.pop_back ();
			cur->name = n;
			any = true;
			continue;
		}
		if (cur && !w.empty () && w [0] == "end") { cur = 0; continue; }
		if (cur) {
			if (!w.empty () && w [0] == "header") {
				if (w.size () > 1) cur->bg = atoi (w [1].c_str ());
				if (w.size () > 2) cur->hdr1 = atoi (w [2].c_str ());
			}
			cur->lines.push_back (l);
		} else if (!any) head.push_back (l);
	}
	return any || file_exists (rt);
}

bool RoomSet::save () const {
	std::string t;
	for (auto &l : head) t += l + "\n";
	for (auto &r : rooms) {
		t += "room " + r.name + "\n";
		for (auto &l : r.lines) t += l + "\n";
		t += "end\n\n";
	}
	return write_file (path, t);
}

int RoomSet::find (const std::string &name) const {
	for (size_t i = 0; i < rooms.size (); i ++) if (rooms [i].name == name) return (int) i;
	return -1;
}

int RoomSet::backdrop_index (int n) const {
	int k = 0;
	for (size_t i = 0; i < rooms.size (); i ++) if (rooms [i].is_backdrop () && ++ k == n) return (int) i;
	return -1;
}

int RoomSet::add (const std::string &name, int like) {
	RoomDesign r;
	r.name = name;
	if (like >= 0 && like < (int) rooms.size ()) { r.bg = rooms [like].bg; r.hdr1 = 0; }
	r.lines.push_back ("header " + std::to_string (r.bg) + " 0");
	rooms.push_back (r);
	return (int) rooms.size () - 1;
}

/* the screen: tile and attribute per cell */
struct Screen {
	unsigned char tile [24][32], attr [24][32];
	bool drawn [24][32];
};

static void fill (Screen &s, int x, int y, int x2, int y2, int code, int attr, int w, int h, bool zz) {
	for (int r = y; r <= y2 && r < 22; r ++)
		for (int c = x; c <= x2 && c < 32; c ++) {
			int t;
			if (zz) t = code + ((c - x + r - y) & 1);
			else if (code == 255) t = 255;
			else t = code + ((r - y) % h) * w + ((c - x) % w);
			if (t == 255) continue;     /* an invisible wall: nothing drawn */
			s.tile [r][c] = (unsigned char) t;
			s.attr [r][c] = (unsigned char) attr;
			s.drawn [r][c] = true;
		}
}

static void objects (const RoomDesign &d, Screen &s) {
	for (const std::string &l : d.lines) {
		auto w = words (l);
		if (w.empty ()) continue;
		std::vector<int> v;
		for (size_t i = 1; i < w.size (); i ++) v.push_back (atoi (w [i].c_str ()));
		if (w [0] == "char" && v.size () >= 4) fill (s, v [0], v [1], v [0], v [1], v [2], v [3], 1, 1, false);
		else if (w [0] == "rect" && v.size () >= 6) fill (s, v [0], v [1], v [4], v [5], v [2], v [3], 1, 1, false);
		else if (w [0] == "zigzag" && v.size () >= 6) fill (s, v [0], v [1], v [4], v [5], v [2], v [3], 1, 1, true);
		else if (w [0] == "pattern" && v.size () >= 8) fill (s, v [0], v [1], v [4], v [5], v [2], v [3], std::max (1, v [6]), std::max (1, v [7]), false);
	}
}

void RoomSet::render (int room, unsigned char *rgb) const {
	Screen s;
	memset (s.tile, 0, sizeof s.tile);
	memset (s.attr, 7, sizeof s.attr);
	memset (s.drawn, 0, sizeof s.drawn);
	if (room >= 0 && room < (int) rooms.size ()) {
		const RoomDesign &d = rooms [room];
		int b = d.bg ? backdrop_index (d.bg) : -1;
		if (b >= 0 && b != room) objects (rooms [b], s);
		objects (d, s);
	}
	for (int r = 0; r < 22; r ++)
		for (int c = 0; c < 32; c ++) {
			int a = s.attr [r][c], t = s.tile [r][c];
			int br = (a & 64) ? 8 : 0;
			unsigned char ir, ig, ib, pr, pg, pb;
			zx_colour ((a & 7) | br, ir, ig, ib);
			zx_colour (((a >> 3) & 7) | br, pr, pg, pb);
			for (int y = 0; y < 8; y ++) {
				int bits = tiles.empty () ? 0 : tiles [t * 8 + y];
				unsigned char *o = rgb + ((r * 8 + y) * 256 + c * 8) * 3;
				for (int x = 0; x < 8; x ++, o += 3) {
					bool ink = bits & (128 >> x);
					o [0] = ink ? ir : pr; o [1] = ink ? ig : pg; o [2] = ink ? ib : pb;
				}
			}
		}
}
