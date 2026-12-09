/*
 * TOTETE Studio - pixeleditor.h
 * gfx/tiles.png and gfx/sprites.png, pixel by pixel.
 *
 * Tiles: click a tile in the sheet; W x H (in characters) edits W*H
 *   tiles in a row as one W*8 x H*8 picture, laid out as the room
 *   editor's Pattern tool lays them (tile + row * W + column): draw the
 *   picture, then a pattern of that tile and size draws it in a room.
 *   Ink and paper.
 *   What the tile does (gfx/tiles.txt, for the first tile selected):
 *   nothing, conveyor left / right, crumbles; its frames (an animation,
 *   or how it crumbles). Tiles that do something have a mark in the sheet.
 * Sprites: click a frame; ink, paper and see-through, edited in place.
 *   A frame with paper of its own has its own mask (red in the file);
 *   one without has the automatic mask (paper around the ink), shown and
 *   kept until paper is painted. Add row: 16 more frames.
 *
 * Tools: Pencil (P), Line (L), Box (R), Filled box (F), Fill (B). Left
 * button: the first colour, right button: the second; X swaps them.
 * Flip (H, V), Rotate (T), arrows shift (wrapping), Invert (I), Clear
 * (Delete), Ctrl+C / Ctrl+V, Ctrl+Z / Ctrl+Y.
 */
#pragma once
#include <FL/Fl_Check_Button.H>
#include "editors.h"
#include "pixels.h"
#include "tileprops.h"
#include <vector>
#include <memory>

class SheetView;
class PixelCanvas;
class PatternPreview;
class Fl_Spinner;
class Fl_Button;
class Fl_Box;
class Fl_Scroll;
class Fl_Group;
class Fl_Choice;
class Fl_Input;

class PixelEditor : public Editor {
	friend class SheetView;
	friend class PixelCanvas;
	friend class PatternPreview;
	std::string path, figures_path, tprops_path;
	Sheet sheet;
	bool modified = false;
	TileProps tprops;                   // gfx/tiles.txt (tiles only)
	bool tprops_dirty = false;
	Fl_Box *l_does;
	Fl_Choice *ch_does;
	Fl_Input *in_frames;
	Fl_Check_Button *k_face;            // sprites: the figure has mirrored frames (sprites.txt "face")
	void show_tprops ();
	void set_tprops ();
	std::string warning;                // shown once in the note
	struct Fig { int first; std::string name; bool face; };
	std::vector<Fig> figs;
	std::vector<std::vector<unsigned char>> undo_s, redo_s;
	struct Clip { int w = 0, h = 0; std::vector<uint8_t> s; } clip;

	Fl_Scroll *sheet_scroll;
	SheetView *sheet_view;
	PixelCanvas *canvas;
	PatternPreview *preview;
	Fl_Group *panel;
	Fl_Box *l_sel, *l_tools, *l_colours, *l_ops, *l_note, *l_pattern;
	Fl_Button *t_btn [5], *c_btn [3], *b_swap;
	Fl_Button *o_btn [11];
	Fl_Spinner *s_w, *s_h;
	Fl_Button *b_addrow, *b_mask;
	void build (int x, int y, int w, int h);
	void load_figures ();
	void gfx_changed () override { load_figures (); update_labels (); redraw (); }
	void layout_sheet ();
public:
	bool sprites = false;
	int sel = 0, pw = 1, ph = 1;        // tiles: the first tile and the pattern size in characters
	int tool = 0;                       // 0 pencil 1 line 2 box 3 filled box 4 fill
	int col [2] = { PX_INK, PX_PAPER }; // left / right button

	PixelEditor (int x, int y, int w, int h, const std::string &png);
	bool dirty () const override { return modified || tprops_dirty; }
	bool save () override;
	void reload () override;
	void set_face (bool on);            // the selected frame's figure: face or not
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return path; }
	int handle (int e) override;

	/* the picture being edited: width and height in pixels, its pixels */
	int pic_w () const { return sprites ? 16 : pw * 8; }
	int pic_h () const { return sprites ? 16 : ph * 8; }
	std::vector<uint8_t> get_pic () const;
	void put_pic (const std::vector<uint8_t> &p, const std::vector<uint8_t> &before);
	bool own_mask () const;
	void snapshot ();
	void undo ();
	void redo ();
	void touch ();                      // the sheet changed
	void select (int i);
	void set_size (int w, int h);
	void set_tool (int t);
	void set_colour (int button, int c);
	void op (int which);                // 0 flip h 1 flip v 2 rotate 3-6 shift l r u d 7 invert 8 clear 9 copy 10 paste
	void add_row ();
	void toggle_mask ();
	void update_labels ();
	/* for tests */
	void test_paint (int x, int y, int c);
};
