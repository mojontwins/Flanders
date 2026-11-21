/*
 * TOTETE Studio - pixels.h
 * gfx/tiles.png and gfx/sprites.png as the tools read them (conv.c):
 *   tiles.png    256x64, 32 tiles a row; a pixel is ink if it is light
 *   sprites.png  256 wide, 16x16 frames, 16 a row. A frame with red
 *                pixels has its own mask: red see-through, dark ink,
 *                light paper. A frame without red: light ink, the rest
 *                see-through, and the mask made around the ink (the
 *                "automatic" mask: the paper is what the ink encloses or
 *                touches).
 */
#pragma once
#include <string>
#include <vector>
#include <cstdint>

enum { PX_CLEAR = 0, PX_INK = 1, PX_PAPER = 2 };   // see-through / ink / paper

struct Frame {
	uint8_t s [16][16];                 // PX_*
	bool own_mask = false;              // red in the file; else: paper is automatic
};

/* the paper of the automatic mask, for frames without one of their own
   (conv.c's auto_mask, to the letter) */
void auto_paper (Frame &f);

class Sheet {
public:
	int w = 0, h = 0;
	std::vector<unsigned char> rgb;     // w * h * 3; see-through pixels of the file made solid
	bool load (const std::string &png, bool sprites);
	bool save (const std::string &png) const;
	/* tiles */
	bool tile_px (int t, int x, int y) const;
	void set_tile_px (int t, int x, int y, bool ink);
	/* sprites */
	int frames () const { return (h / 16) * 16; }
	Frame frame (int f) const;          // with the automatic paper filled in, if it has no mask of its own
	void put_frame (int f, const Frame &fr);
	void add_row ();
private:
	const unsigned char *at (int x, int y) const { return &rgb [(y * w + x) * 3]; }
	unsigned char *at (int x, int y) { return &rgb [(y * w + x) * 3]; }
};
