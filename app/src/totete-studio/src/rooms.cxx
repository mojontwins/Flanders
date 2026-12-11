/*
 * TOTETE Studio - rooms.cxx
 */
#include "rooms.h"
#include "pixels.h"
#include "files.h"
#include <FL/Fl_PNG_Image.H>
#include <sstream>
#include <cstring>
#include <cstdlib>
#include <map>
#include <filesystem>
#include <algorithm>
#include <cstdio>
#include <FL/Fl_Image.H>
extern "C" {
#include "totete.h"
}

/* ====================================================================== */
/* Block art                                                               */
/* ====================================================================== */

static std::string g_art_gfx;
static std::map<std::string, ArtPiece> g_art;

void art_dir (const std::string &gfx0) {
	std::string gfx = std::filesystem::path (gfx0).lexically_normal ().string ();
	while (gfx.size () > 1 && (gfx.back () == '/' || gfx.back () == '\\')) gfx.pop_back ();
	if (gfx != g_art_gfx) { g_art.clear (); g_art_gfx = gfx; }
}
const std::string &art_dir () { return g_art_gfx; }

static std::string art_path (const std::string &name) { return join (join (g_art_gfx, "art"), name + ".png"); }

static int zx_index (const unsigned char *c) {
	int best = 0, bd = 1 << 30;
	for (int i = 0; i < 16; i ++) {
		unsigned char r, g, b;
		int v = (i & 8) ? 255 : 205;
		r = (i & 2) ? v : 0; g = (i & 4) ? v : 0; b = (i & 1) ? v : 0;
		int d = (c [0] - r) * (c [0] - r) + (c [1] - g) * (c [1] - g) + (c [2] - b) * (c [2] - b);
		if (d < bd) { bd = d; best = i; }
	}
	return best;
}

/* as art.c reads it (leniently: a cell it would refuse takes its first two
   colours) */
static bool art_read (const std::string &path, ArtPiece &a) {
	Fl_PNG_Image img (path.c_str ());
	if (img.fail () || img.w () % 8 || img.h () % 8 || !img.w () || !img.data () || !img.data () [0]) return false;
	const unsigned char *d = (const unsigned char *) img.data () [0];
	int depth = img.d (), ld = img.ld () ? img.ld () : img.w () * depth;
	a.w = img.w () / 8; a.h = img.h () / 8;
	a.cells.assign (a.w * a.h, -1);
	for (int cy = 0; cy < a.h; cy ++)
		for (int cx = 0; cx < a.w; cx ++) {
			int qc [4], nt = 0;
			for (int q = 0; q < 4; q ++) {
				const unsigned char *p = d + (cy * 8 + (q >> 1) * 4 + 1) * ld + (cx * 8 + (q & 1) * 4 + 1) * depth;
				bool op = depth == 4 ? p [3] >= 128 : depth == 2 ? p [1] >= 128 : true;
				unsigned char c [3] = { p [0], depth >= 3 ? p [1] : p [0], depth >= 3 ? p [2] : p [0] };
				qc [q] = op ? zx_index (c) : -1;
				if (qc [q] < 0) nt ++;
			}
			if (nt == 4) continue;
			int cols [2] = { -1, -1 }, br = 0;
			for (int q = 0; q < 4; q ++) {
				int k = qc [q] < 0 ? 0 : qc [q] & 7;
				if (k && qc [q] >= 8) br = 1;
				if (cols [0] < 0) cols [0] = k;
				else if (k != cols [0] && cols [1] < 0) cols [1] = k;
			}
			if (cols [1] < 0) cols [1] = cols [0];
			static const int bit [4] = { 2, 1, 8, 4 };
			int code = 0;
			for (int q = 0; q < 4; q ++) if ((qc [q] < 0 ? 0 : qc [q] & 7) == cols [1] && cols [1] != cols [0]) code |= bit [q];
			a.cells [cy * a.w + cx] = (short) (code | cols [1] << 4 | cols [0] << 7 | br << 10);
		}
	a.ok = true;
	return true;
}

const ArtPiece *art_get (const std::string &name) {
	auto it = g_art.find (name);
	std::string path = art_path (name);
	long long st = file_stamp (path);
	if (it != g_art.end () && (it->second.mine || it->second.stamp == st)) return it->second.ok ? &it->second : nullptr;
	ArtPiece a;
	a.stamp = st;
	if (st) art_read (path, a);
	g_art [name] = a;
	return a.ok ? &g_art [name] : nullptr;
}

void art_put (const std::string &name, const ArtPiece &p) {
	ArtPiece a = p;
	a.ok = true; a.mine = true;
	g_art [name] = a;
}

void art_forget (const std::string &name) { g_art.erase (name); }

bool art_save (const std::string &name, const ArtPiece &p) {
	if (p.w < 1 || p.h < 1) return false;
	make_dir (join (g_art_gfx, "art"));
	std::vector<unsigned char> px ((size_t) p.w * 8 * p.h * 8 * 4, 0);
	for (int cy = 0; cy < p.h; cy ++)
		for (int cx = 0; cx < p.w; cx ++) {
			int v = p.cells [cy * p.w + cx];
			if (v < 0) continue;
			int code = v & 15, br = (v >> 10) & 1;
			for (int y = 0; y < 8; y ++)
				for (int x = 0; x < 8; x ++) {
					static const int bit [4] = { 2, 1, 8, 4 };
					bool ink = code & bit [(y / 4) * 2 + x / 4];
					int c = ink ? (v >> 4) & 7 : (v >> 7) & 7;
					unsigned char *o = &px [(((size_t) cy * 8 + y) * p.w * 8 + cx * 8 + x) * 4];
					int lv = (br && c) ? 255 : 205;
					o [0] = (c & 2) ? lv : 0; o [1] = (c & 4) ? lv : 0; o [2] = (c & 1) ? lv : 0; o [3] = 255;
				}
		}
	std::string path = art_path (name);
	if (fl_write_png (path.c_str (), (const char *) px.data (), p.w * 8, p.h * 8, 4) != 0) return false;
	ArtPiece a = p;
	a.ok = true; a.mine = false; a.stamp = file_stamp (path);
	g_art [name] = a;
	return true;
}

std::vector<std::string> art_names () {
	std::vector<std::string> v;
	for (const std::string &f : list_dir (join (g_art_gfx, "art")))
		if (f.size () > 4 && f.substr (f.size () - 4) == ".png") v.push_back (f.substr (0, f.size () - 4));
	std::sort (v.begin (), v.end ());
	return v;
}

int art_bytes (const ArtPiece &p) {
	Buf b = {0};
	art_encode (p.cells.data (), p.w, p.h, &b);
	int n = b.n;
	free (b.b);
	return n;
}

void zx_colour (int i, unsigned char &r, unsigned char &g, unsigned char &b) {
	int v = (i & 8) ? 255 : 215;
	r = (i & 2) ? v : 0;
	g = (i & 4) ? v : 0;
	b = (i & 1) ? v : 0;
}

bool RoomSet::load_tiles (const std::string &png) {
	tiles_path = png;
	tiles.assign (256 * 8, 0);
	crgb.clear ();
	cpc = false;
	Fl_PNG_Image img (png.c_str ());
	if (!img.fail () && img.w () == 128 && img.h () >= 64 && img.data () && img.data () [0]) {
		/* a CPC tileset: 4x8 tiles, 32 a row, their own colours */
		const unsigned char *d = (const unsigned char *) img.data () [0];
		int depth = img.d (), ld = img.ld () ? img.ld () : img.w () * depth;
		cpc = true;
		crgb.assign (256 * 64 * 3, 0);
		for (int t = 0; t < 256; t ++)
			for (int y = 0; y < 8; y ++)
				for (int x = 0; x < 8; x ++) {
					const unsigned char *p = d + ((t / 32) * 8 + y) * ld + ((t % 32) * 4 + x / 2) * depth;
					unsigned char *o = &crgb [((t * 8 + y) * 8 + x) * 3];
					if (depth >= 3) { o [0] = p [0]; o [1] = p [1]; o [2] = p [2]; }
					else o [0] = o [1] = o [2] = p [0];
				}
		return true;
	}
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
	{
		std::string g = rt;
		size_t k = g.find_last_of ("/\\");
		art_dir (k == std::string::npos ? "." : g.substr (0, k));
	}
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
		else if (w [0] == "art" && w.size () >= 4) {
			const ArtPiece *a = art_get (w [1]);
			int x = atoi (w [2].c_str ()), y = atoi (w [3].c_str ());
			if (a)
				for (int r = 0; r < a->h; r ++)
					for (int c = 0; c < a->w; c ++) {
						int v = a->cells [r * a->w + c];
						if (v < 0 || y + r > 21 || x + c > 31) continue;
						s.tile [y + r][x + c] = (unsigned char) (152 + (v & 15));
						s.attr [y + r][x + c] = (unsigned char) ArtPiece::attr_of (v);
						s.drawn [y + r][x + c] = true;
					}
		}
	}
}

void RoomSet::render (int room, unsigned char *rgb, unsigned char *attrs) const {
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
			if (attrs) attrs [r * 32 + c] = (unsigned char) a;
			if (cpc) {
				for (int y = 0; y < 8; y ++)
					memcpy (rgb + ((r * 8 + y) * 256 + c * 8) * 3, &crgb [((t * 8 + y) * 8) * 3], 24);
				continue;
			}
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

void RoomSet::tile_px (int t, int x, int y, int a, unsigned char *o) const {
	t &= 255; x &= 7; y &= 7;
	if (cpc) { memcpy (o, &crgb [((t * 8 + y) * 8 + x) * 3], 3); return; }
	int br = (a & 64) ? 8 : 0;
	bool ink = tile_row (t, y) & (128 >> x);
	zx_colour (ink ? ((a & 7) | br) : (((a >> 3) & 7) | br), o [0], o [1], o [2]);
}

/* ====================================================================== */
/* Objects                                                                 */
/* ====================================================================== */

std::string RoomObj::line () const {
	char b [128];
	if (kind == "char") snprintf (b, sizeof b, "char %d %d %d %d", x, y, code, attr);
	else if (kind == "rect" || kind == "zigzag") snprintf (b, sizeof b, "%s %d %d %d %d %d %d", kind.c_str (), x, y, code, attr, x2, y2);
	else if (kind == "pattern") snprintf (b, sizeof b, "pattern %d %d %d %d %d %d %d %d", x, y, code, attr, x2, y2, w, h);
	else if (kind == "art") snprintf (b, sizeof b, "art %s %d %d", name.c_str (), x, y);
	else return raw;
	return b;
}

bool RoomObj::covers (int cx, int cy) const {
	if (kind.empty ()) return false;
	if (kind == "char") return cx == x && cy == y;
	return cx >= x && cx <= x2 && cy >= y && cy <= y2;
}

std::vector<RoomObj> RoomDesign::objects () const {
	std::vector<RoomObj> v;
	for (const std::string &l : lines) {
		auto w = words (l);
		RoomObj o;
		std::vector<int> n;
		for (size_t i = 1; i < w.size (); i ++) n.push_back (atoi (w [i].c_str ()));
		if (!w.empty () && w [0] == "header") continue;
		if (!w.empty () && w [0] == "char" && n.size () >= 4) { o.kind = "char"; o.x = o.x2 = n [0]; o.y = o.y2 = n [1]; o.code = n [2]; o.attr = n [3]; }
		else if (!w.empty () && (w [0] == "rect" || w [0] == "zigzag") && n.size () >= 6) { o.kind = w [0]; o.x = n [0]; o.y = n [1]; o.code = n [2]; o.attr = n [3]; o.x2 = n [4]; o.y2 = n [5]; }
		else if (!w.empty () && w [0] == "pattern" && n.size () >= 8) { o.kind = "pattern"; o.x = n [0]; o.y = n [1]; o.code = n [2]; o.attr = n [3]; o.x2 = n [4]; o.y2 = n [5]; o.w = n [6]; o.h = n [7]; }
		else if (!w.empty () && w [0] == "art" && w.size () >= 4) {
			const ArtPiece *a = art_get (w [1]);
			o.kind = "art"; o.name = w [1]; o.x = atoi (w [2].c_str ()); o.y = atoi (w [3].c_str ());
			o.w = a ? a->w : 1; o.h = a ? a->h : 1;
			o.x2 = o.x + o.w - 1; o.y2 = o.y + o.h - 1;
		}
		else o.raw = l;
		v.push_back (o);
	}
	return v;
}

void RoomDesign::set_objects (const std::vector<RoomObj> &o) {
	lines.clear ();
	lines.push_back ("header " + std::to_string (bg) + " " + std::to_string (hdr1));
	for (auto &x : o) lines.push_back (x.line ());
}

/* ====================================================================== */
/* Sprites                                                                 */
/* ====================================================================== */

bool SpriteSheet::load (const std::string &png) {
	rows.clear (); paper_rows.clear (); crgba.clear (); frames = 0; cpc = false;
	{
		Fl_PNG_Image img (png.c_str ());
		if (!img.fail () && img.w () == 128 && img.h () >= 16 && img.data () && img.data () [0]) {
			/* CPC: 8x16 frames, 16 a row; transparent pixels see-through */
			const unsigned char *d = (const unsigned char *) img.data () [0];
			int depth = img.d (), ld = img.ld () ? img.ld () : img.w () * depth;
			cpc = true;
			frames = (img.h () / 16) * 16;
			crgba.assign ((size_t) frames * 16 * 16 * 4, 0);
			for (int f = 0; f < frames; f ++)
				for (int y = 0; y < 16; y ++)
					for (int x = 0; x < 16; x ++) {
						const unsigned char *p = d + ((f / 16) * 16 + y) * ld + ((f % 16) * 8 + x / 2) * depth;
						unsigned char *o = &crgba [((f * 16 + y) * 16 + x) * 4];
						bool op = depth == 4 ? p [3] >= 128 : depth == 2 ? p [1] >= 128 : true;
						if (depth >= 3) { o [0] = p [0]; o [1] = p [1]; o [2] = p [2]; }
						else o [0] = o [1] = o [2] = p [0];
						o [3] = op ? 255 : 0;
					}
			return true;
		}
	}
	Sheet sh;
	if (!sh.load (png, true) || sh.w < 256) return false;
	frames = sh.frames ();
	rows.assign (frames * 16, 0);
	paper_rows.assign (frames * 16, 0);
	for (int f = 0; f < frames; f ++) {
		Frame fr = sh.frame (f);
		for (int y = 0; y < 16; y ++)
			for (int x = 0; x < 16; x ++) {
				if (fr.s [y][x] == PX_INK) rows [f * 16 + y] |= 0x8000 >> x;
				if (fr.s [y][x] == PX_PAPER) paper_rows [f * 16 + y] |= 0x8000 >> x;
			}
	}
	return true;
}

bool SpriteSheet::pixel (int f, int x, int y) const {
	if (f < 0 || f >= frames || x < 0 || x > 15 || y < 0 || y > 15) return false;
	return rows [f * 16 + y] & (0x8000 >> x);
}
