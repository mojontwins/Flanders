/*
 * TOTETE Studio - rooms.h
 * gfx/rooms.txt (roomed's format) and gfx/tiles.png, drawn as the engine
 * draws them (printer.h's room_draw): a backdrop first, then the objects
 * in order; colours from the attribute (FLASH not shown, BRIGHT brighter).
 * Lines of rooms.txt are kept as they are: the room editor (phase 5)
 * changes objects, this keeps the rest.
 */
#pragma once
#include <string>
#include <vector>

/* gfx/art/NAME.png: a piece of block art (the tools' art.c), w x h cells,
   each -1 (transparent) or ROM block code 0-15 | ink << 4 | paper << 7 |
   BRIGHT << 10. Read once (again when the file changes); an editor may put
   a piece of its own in (art_put) that the file doesn't have yet. */
struct ArtPiece {
	int w = 0, h = 0;
	std::vector<short> cells;
	bool ok = false;
	long long stamp = 0;
	bool mine = false;                  // put by an editor: not read from the file
	short at (int c, int r) const { return c >= 0 && r >= 0 && c < w && r < h ? cells [r * w + c] : (short) -1; }
	static int attr_of (int v) { return ((v >> 4) & 7) | ((v >> 7) & 7) << 3 | ((v >> 10) & 1) << 6; }
};
void art_dir (const std::string &gfx);              // the project's gfx/ (RoomSet::load sets it)
const std::string &art_dir ();
const ArtPiece *art_get (const std::string &name);  // null: no such piece (or unreadable)
void art_put (const std::string &name, const ArtPiece &p);
void art_forget (const std::string &name);          // read from the file again next time
bool art_save (const std::string &name, const ArtPiece &p);   // its png
std::vector<std::string> art_names ();              // gfx/art/*.png
int art_bytes (const ArtPiece &p);                  // its BLK stream (art.c)

/* an object of a room: char, rect, pattern, zigzag, art; anything else (a
   comment) is kept as its line (kind "") */
struct RoomObj {
	std::string kind, raw, name;        // name: art's piece
	int x = 0, y = 0, code = 0, attr = 0x47, x2 = 0, y2 = 0, w = 1, h = 1;
	std::string line () const;
	bool covers (int cx, int cy) const;
	bool sized () const { return kind != "char" && kind != "art"; }
};

struct RoomDesign {
	std::string name;
	int bg = 0, hdr1 = 0;               // header: backdrop (0 none, n: the nth "bg" room), HDR1
	std::vector<std::string> lines;     // its lines after "room NAME", up to "end" (not included)
	bool is_backdrop () const { return name.rfind ("bg ", 0) == 0; }
	std::vector<RoomObj> objects () const;          // its objects, in drawing order
	void set_objects (const std::vector<RoomObj> &o);   // and the header line
};

class RoomSet {
	std::vector<unsigned char> tiles;   // 256 tiles x 8 bytes (white = ink)
	std::vector<unsigned char> crgb;    // CPC: 256 tiles x 8 x 8 RGB (pixels doubled)
	std::vector<std::string> head;      // lines before the first room
public:
	bool cpc = false;                   // tiles.png 128 wide: a CPC game
	std::vector<RoomDesign> rooms;
	std::string path, tiles_path;
	bool load (const std::string &rooms_txt, const std::string &tiles_png);
	bool load_tiles (const std::string &tiles_png);
	bool save () const;
	int find (const std::string &name) const;
	int backdrop_index (int n) const;    // the nth "bg" room (from 1); -1
	/* the room as the Spectrum shows it: 256 x 176 RGB (rows 0-21) */
	void render (int room, unsigned char *rgb, unsigned char *attrs = nullptr) const;   // attrs: 22 x 32
	/* a new empty room, with the header of `like` (its backdrop) */
	int add (const std::string &name, int like);
	unsigned char tile_row (int t, int y) const { return tiles.empty () ? 0 : tiles [(t & 255) * 8 + (y & 7)]; }
	/* pixel (x, y) of tile t (8 x 8; a CPC tile's pixels are doubled) in
	   colour attr (ZX; the CPC's are the tile's own) */
	void tile_px (int t, int x, int y, int attr, unsigned char *rgb) const;
};

/* gfx/sprites.png: 16x16 frames, 16 a row (pixels.h: ink, paper, mask) */
class SpriteSheet {
	std::vector<unsigned short> rows, paper_rows;   // per frame, 16 rows of 16 bits
	std::vector<unsigned char> crgba;   // CPC: frames x 16 x 16 RGBA (8 x 16, doubled)
public:
	int frames = 0;
	bool cpc = false;                   // sprites.png 128 wide: 8x16 frames
	/* CPC: the colour of a pixel (16 x 16, doubled); false: see-through */
	bool cpc_px (int frame, int x, int y, unsigned char *rgb) const {
		if (!cpc || frame < 0 || frame >= frames || x < 0 || x > 15 || y < 0 || y > 15) return false;
		const unsigned char *p = &crgba [((frame * 16 + y) * 16 + x) * 4];
		rgb [0] = p [0]; rgb [1] = p [1]; rgb [2] = p [2];
		return p [3] != 0;
	}
	bool load (const std::string &png);
	bool pixel (int frame, int x, int y) const;
	bool paper (int frame, int x, int y) const {
		return frame >= 0 && frame < frames && x >= 0 && x < 16 && y >= 0 && y < 16 && (paper_rows [frame * 16 + y] & (0x8000 >> x));
	}
};

/* the Spectrum's colours: index 0-15 (8+ bright) */
void zx_colour (int i, unsigned char &r, unsigned char &g, unsigned char &b);
