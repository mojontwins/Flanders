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

/* an object of a room: char, rect, pattern, zigzag; anything else (a
   comment) is kept as its line (kind "") */
struct RoomObj {
	std::string kind, raw;
	int x = 0, y = 0, code = 0, attr = 0x47, x2 = 0, y2 = 0, w = 1, h = 1;
	std::string line () const;
	bool covers (int cx, int cy) const;
	bool sized () const { return kind != "char"; }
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
	std::vector<std::string> head;      // lines before the first room
public:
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
};

/* gfx/sprites.png: 16x16 frames, 16 a row (pixels.h: ink, paper, mask) */
class SpriteSheet {
	std::vector<unsigned short> rows, paper_rows;   // per frame, 16 rows of 16 bits
public:
	int frames = 0;
	bool load (const std::string &png);
	bool pixel (int frame, int x, int y) const;
	bool paper (int frame, int x, int y) const {
		return frame >= 0 && frame < frames && x >= 0 && x < 16 && y >= 0 && y < 16 && (paper_rows [frame * 16 + y] & (0x8000 >> x));
	}
};

/* the Spectrum's colours: index 0-15 (8+ bright) */
void zx_colour (int i, unsigned char &r, unsigned char &g, unsigned char &b);
