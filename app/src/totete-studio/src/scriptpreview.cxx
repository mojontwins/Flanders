/*
 * TOTETE Studio - scriptpreview.cxx
 */
#include "scriptpreview.h"
#include "files.h"
#include "theme.h"
#include "i18n.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <filesystem>
#include <sstream>
#include <algorithm>
#include <cstring>
#include <cctype>

namespace fs = std::filesystem;

static const int HEAD = 22, FOOT = 40;

ScriptPreview::ScriptPreview (int x, int y, int w, int h, const std::string &d) : Fl_Widget (x, y, w, h), dir (d) {
	rgb.resize (256 * 176 * 3);
}

static long long mtime (const std::string &p) {
	std::error_code ec;
	auto t = fs::last_write_time (p, ec);
	return ec ? 0 : (long long) t.time_since_epoch ().count ();
}

/* map.txt, rooms.txt, tiles.png: again if they changed */
bool ScriptPreview::refresh_data () {
	std::string m = join (dir, "gfx/map.txt"), r = join (dir, "gfx/rooms.txt"), t = join (dir, "gfx/tiles.png");
	long long s = mtime (m) ^ (mtime (r) * 3) ^ (mtime (t) * 7);
	if (s == stamp) return true;
	stamp = s;
	map = MapFile ();
	rooms = RoomSet ();
	return map.load (m) && rooms.load (r, t);
}

static std::vector<std::string> upper_words (const std::string &l) {
	std::vector<std::string> w;
	std::string cur;
	for (char c : l) {
		if (c == '#' || c == ';') break;
		if (isalnum ((unsigned char) c) || c == '_' || c == '$' || c == '%') cur += c;
		else {
			if (!cur.empty ()) { w.push_back (cur); cur.clear (); }
			if (c == '=') w.push_back ("=");
			if (c == '"') break;        // the rest is a text
		}
	}
	if (!cur.empty ()) w.push_back (cur);
	return w;
}

static std::string up (std::string s) { for (char &c : s) c = (char) toupper ((unsigned char) c); return s; }

/* a room: its number or its name (-1: not a room) */
int ScriptPreview::resolve (const std::string &w) const {
	if (w.empty ()) return -1;
	if (isdigit ((unsigned char) w [0])) {
		int n = atoi (w.c_str ());
		return n >= 0 && n < (int) map.rooms.size () ? n : -1;
	}
	return map.find (w);
}

/* top to the cursor's line: the section's room, and the clause's (an IF
   NPANT = n among its conditions) */
void ScriptPreview::follow (const char *text, int line) {
	refresh_data ();
	int sec = -1, cl = -1, prev = room;
	bool in_clause = false, in_section = false;
	std::istringstream in (text ? text : "");
	std::string l;
	for (int n = 1; n <= line && std::getline (in, l); n ++) {
		auto w = upper_words (l);
		if (w.empty ()) continue;
		std::string k = up (w [0]);
		if (k == "END") {
			if (in_clause) { in_clause = false; if (n < line) cl = -1; }
			else if (in_section) { in_section = false; if (n < line) sec = -1; }
			continue;
		}
		if (!in_section) {
			cl = -1;
			if (k == "ENTERING" || k == "PRESS" || k == "PLAYER" || k == "ON" || k == "SUB") {
				in_section = true;
				sec = -1;
				if (k == "ENTERING" && w.size () >= 3 && up (w [1]) == "SCREEN") sec = resolve (w [2]);
				if (k == "PRESS" && w.size () >= 4 && up (w [2]) == "AT" && up (w [3]) != "ANY") sec = resolve (w [3]);
			}
			continue;
		}
		if (k == "IF") {
			if (!in_clause) { in_clause = true; cl = -1; }
			if (w.size () >= 4 && (up (w [1]) == "NPANT" || up (w [1]) == "PANT") && w [2] == "=") {
				int r = resolve (w [3]);
				if (r >= 0) cl = r;
			}
		}
	}
	int r = cl >= 0 ? cl : sec;
	room = r >= 0 ? r : -1;
	if (room != prev) redraw ();
}

void ScriptPreview::draw () {
	const Theme &T = theme ();
	fl_color (FL_BACKGROUND_COLOR);
	fl_rectf (x (), y (), w (), h ());
	z = std::max (1, std::min ((w () - 16) / 256, (h () - HEAD - FOOT) / 176));
	ox = x () + (w () - 256 * z) / 2;
	oy = y () + HEAD;
	fl_font (FL_HELVETICA_BOLD, 13);
	fl_color (T.text_fg);
	if (room < 0 || room >= (int) map.rooms.size ()) {
		fl_font (FL_HELVETICA, 12);
		fl_draw (tr ("spv.none"), x () + 8, oy, w () - 16, 176 * z, FL_ALIGN_TOP_LEFT | FL_ALIGN_WRAP | FL_ALIGN_INSIDE);
		return;
	}
	char b [160];
	snprintf (b, sizeof b, "#%d  %s", room, map.rooms [room].name.c_str ());
	fl_draw (b, x () + 8, y () + 16);
	int d = rooms.find (map.rooms [room].draws ());
	if (d >= 0) rooms.render (d, rgb.data ());
	else std::fill (rgb.begin (), rgb.end (), 0);
	big.resize ((size_t) 256 * z * 176 * z * 3);
	unsigned char *o = big.data ();
	for (int yy = 0; yy < 176 * z; yy ++) {
		const unsigned char *s = &rgb [(size_t) (yy / z) * 256 * 3];
		for (int xx = 0; xx < 256 * z; xx ++) { const unsigned char *p = s + (xx / z) * 3; *o ++ = p [0]; *o ++ = p [1]; *o ++ = p [2]; }
	}
	fl_draw_image (big.data (), ox, oy, 256 * z, 176 * z, 3);
	if (hx >= 0) {
		fl_color (T.sel);
		fl_rect (ox + hx * 8 * z, oy + hy * 8 * z, 8 * z, 8 * z);
		fl_color (FL_WHITE);
		fl_rectf (ox + px * z, oy + py * z, z, z);
	}
	fl_font (FL_HELVETICA, 12);
	fl_color (T.text_fg);
	if (hx >= 0) snprintf (b, sizeof b, "%s %d, %d    %s %d, %d", tr ("room.cell"), hx, hy, tr ("room.pixel"), px, py);
	else snprintf (b, sizeof b, "%s", "");
	fl_draw (b, x () + 8, oy + 176 * z + 16);
	fl_color (T.out_dim);
	fl_font (FL_HELVETICA, 11);
	fl_draw (tr ("spv.hint"), x () + 8, oy + 176 * z + 20, w () - 16, FOOT, FL_ALIGN_TOP_LEFT | FL_ALIGN_WRAP | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
}

int ScriptPreview::handle (int e) {
	int X = Fl::event_x (), Y = Fl::event_y ();
	bool inside = room >= 0 && X >= ox && Y >= oy && X < ox + 256 * z && Y < oy + 176 * z;
	switch (e) {
	case FL_ENTER: return 1;
	case FL_LEAVE: hx = -1; redraw (); return 1;
	case FL_MOVE:
		if (!inside) { if (hx >= 0) { hx = -1; redraw (); } return 1; }
		px = (X - ox) / z; py = (Y - oy) / z;
		hx = px / 8; hy = py / 8;
		redraw ();
		return 1;
	case FL_PUSH:
		if (!inside || !insert) return 1;
		{
			bool pix = pixels_here && pixels_here ();
			if (Fl::event_state (FL_SHIFT)) pix = !pix;
			char b [32];
			int ax = (X - ox) / z, ay = (Y - oy) / z;
			if (pix) snprintf (b, sizeof b, "%d, %d", ax, ay);
			else snprintf (b, sizeof b, "%d, %d", ax / 8, ay / 8);
			insert (b);
		}
		return 1;
	}
	return Fl_Widget::handle (e);
}
