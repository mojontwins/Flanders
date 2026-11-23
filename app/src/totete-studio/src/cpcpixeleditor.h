/*
 * TOTETE Studio - cpcpixeleditor.h
 * An Amstrad CPC game's gfx/tiles.png (128x64: 256 tiles of 4x8 mode 0
 * pixels, 32 a row) and gfx/sprites.png (128 wide: 8x16 frames, 16 a
 * row), pixel by pixel, in the 16 pens of gfx/palette.txt. Mode 0
 * pixels are twice as wide as tall: they are shown so.
 *
 * Tiles: click one; W x H (in characters) edits W*H tiles in a row as one
 * picture, laid out as the room editor's Pattern tool lays them (tile +
 * row * W + column). Sprites: click a frame; pen 0 is see-through (a
 * transparent pixel in the file).
 *
 * The left mouse button paints the first pen, the right one the second
 * (click a pen with either to choose it); X swaps them. Tools: Pencil
 * (P), Line (L), Box (R), Filled box (F), Fill (B). Flip (H, V), arrows
 * shift (wrapping), Swap pens (I: the two pens trade places in the
 * picture), Clear (Delete), Ctrl+C / Ctrl+V, Ctrl+Z / Ctrl+Y.
 * Palette: the pens' colours (27 to choose from); both PNGs are
 * recoloured to match.
 */
#pragma once
#include "editors.h"
#include <vector>

class CSheetView;
class CPixelCanvas;
class CPreview;
class CPenBox;
class Fl_Spinner;
class Fl_Button;
class Fl_Box;
class Fl_Scroll;
class Fl_Group;

class CpcPixelEditor : public Editor {
	friend class CSheetView;
	friend class CPixelCanvas;
	friend class CPreview;
	friend class CPenBox;
	std::string path, dir;
	int sw = 128, sh = 64;              // the sheet, in pixels
	std::vector<uint8_t> pens;          // w * h
	bool modified = false;
	struct Fig { int first; std::string name; bool face; };
	std::vector<Fig> figs;
	std::vector<std::vector<uint8_t>> undo_s, redo_s;
	struct Clip { int w = 0, h = 0; std::vector<uint8_t> s; } clip;

	Fl_Scroll *sheet_scroll;
	CSheetView *sheet_view;
	CPixelCanvas *canvas;
	CPreview *preview;
	CPenBox *penbox;
	Fl_Group *panel;
	Fl_Box *l_sel, *l_tools, *l_colours, *l_ops, *l_note, *l_pattern;
	Fl_Button *t_btn [5], *b_swap, *b_pal, *b_addrow;
	Fl_Button *o_btn [10];
	Fl_Spinner *s_w, *s_h;
	void build (int x, int y, int w, int h);
	void layout_sheet ();
	bool load_png ();
public:
	bool sprites = false;
	unsigned char pal [16];             // firmware colours
	int sel = 0, pw = 1, ph = 1;
	int tool = 0;
	int col [2] = { 1, 0 };

	CpcPixelEditor (int x, int y, int w, int h, const std::string &png, const std::string &project_dir);
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return path; }
	int handle (int e) override;

	int pic_w () const { return sprites ? 8 : pw * 4; }
	int pic_h () const { return sprites ? 16 : ph * 8; }
	int pen_at (int sx, int sy) const { return (sx >= 0 && sy >= 0 && sx < sw && sy < sh) ? pens [sy * sw + sx] : 0; }
	void sheet_xy (int px, int py, int &sx, int &sy) const;   // picture pixel -> sheet pixel
	std::vector<uint8_t> get_pic () const;
	void put_pic (const std::vector<uint8_t> &p);
	Fl_Color pen_colour (int pen) const;
	void snapshot ();
	void undo ();
	void redo ();
	void touch ();
	void select (int i);
	void set_size (int w, int h);
	void set_tool (int t);
	void set_pen (int button, int pen);
	void op (int which);                // 0 flip h 1 flip v 2-5 shift l r u d 6 swap pens 7 clear 8 copy 9 paste
	void add_row ();
	void edit_palette ();
	void update_labels ();
	/* for tests */
	void test_paint (int x, int y, int pen);
	bool test_palette (int pen, int colour);
};
