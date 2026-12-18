/*
 * TOTETE Studio - roomeditor.h
 * A room: its drawing (rooms.txt, roomed's objects) and its baddies
 * (map.txt), in two layers of the same editor.
 *
 * Tiles: tools Select (S), Char (1), Rect (2), Pattern (3), Zigzag (4);
 *   the tileset, W x H for patterns, INK / PAPER / BRIGHT (solid) / FLASH
 *   (deadly; both: a platform); the backdrop and HDR1; the object list
 *   (drawing order: Up, Down, Delete, Apply). Right click: take the tile
 *   and colour of a cell. With Select, the panel edits the selected object;
 *   drag it to move it, its corner to size it, arrows move it a cell.
 * Baddies: the room's baddies, drawn with their figures and, from the
 *   behaviour's shape (list.txt), the handles of their parameters; drag
 *   them. Add, Delete, and the numbers in the panel. The player's start,
 *   in the start room, is dragged too.
 * Blocks (5): paint 4 x 4 pixels with the ROM block graphics on the room's
 *   own block art (gfx/art/room_NAME.png, the object "art room_NAME X Y",
 *   cut to what is painted); Ctrl erases a cell (see-through), Shift
 *   paints its paper, the right button takes a colour. Save as piece:
 *   that art as gfx/art/NAME.png, a piece of its own. Piece (6): put the
 *   chosen piece of gfx/art (an object "art NAME X Y").
 * Optimise: the same drawing in fewer bytes (roomopt.h).
 * Grid (G), solid cells (K), Ctrl+Z / Ctrl+Y undo / redo. The panel
 *   previews the piece the tool draws; on the room it follows the mouse.
 */
#pragma once
#include "editors.h"
#include "rooms.h"
#include "mapfile.h"
#include <map>

class RoomCanvas;
class TilePicker;
class PiecePreview;
class Fl_Choice;
class Fl_Spinner;
class Fl_Check_Button;
class Fl_Hold_Browser;
class Fl_Button;
class Fl_Box;

struct Behaviour {
	std::string name, shape;
	int id = 0;
	bool tiles = false;
	std::string label [5];              // X1 Y1 X2 Y2 SPEED, if not the usual
	std::string label_es [5];
	std::string help, help_es;          // a line under the form
	bool unused [5] = {};               // a field it doesn't read: greyed
};

struct Figure { std::string name; int first = 0; bool face = false; };

struct Baddie {
	std::string beh, fig, raw;          // raw: a line that isn't a baddie
	bool is_raw = false;
	int v [5] = { 0, 0, 0, 0, 1 };      // X1 Y1 X2 Y2 SPEED
	int ink = 7;                        // sprites: ink (+64); tiles: the attribute
	int tile = 0;                       // tiles: the tile
	std::string line (bool tiles) const;
};

class RoomEditor : public Editor {
	friend class RoomCanvas;
	friend class TilePicker;
	friend class PiecePreview;
	std::string dir, map_path, rooms_path, room_name;
	RoomSet rooms;
	MapFile map;
	SpriteSheet sprites;
	std::vector<Behaviour> behs;
	std::vector<Figure> figs;
	int mi = -1, di = -1;               // the room in map.txt, its drawing in rooms.txt
	std::vector<RoomObj> objs;
	std::vector<Baddie> bads;
	int max_enemies = 3;
	void read_max ();                   // MAX_ENEMIES from config.h (it may have changed)
	bool raise_max (int n);             // MAX_ENEMIES = n in config.h
	bool modified = false;

	/* the panel */
	RoomCanvas *canvas;
	Fl_Group *panel, *p_tiles, *p_bad;
	Fl_Button *l_tiles, *l_bad;
	Fl_Button *t_btn [7];
	Fl_Choice *c_piece;
	Fl_Button *b_mkpiece;
	TilePicker *picker;
	PiecePreview *preview;           // the piece the tool draws
	Fl_Spinner *s_w, *s_h, *s_hdr1;
	Fl_Choice *c_ink, *c_paper, *c_bg;
	Fl_Check_Button *k_bright, *k_flash;
	Fl_Hold_Browser *list;
	Fl_Button *b_up, *b_down, *b_del, *b_apply, *b_opt;
	Fl_Box *note, *status;
	/* baddies */
	Fl_Hold_Browser *blist;
	Fl_Choice *c_beh, *c_fig, *c_bink;
	Fl_Check_Button *k_bbright;
	Fl_Spinner *s_v [5], *s_tile, *s_battr;
	Fl_Button *b_badd, *b_bdel, *b_start;
	Fl_Box *bnote, *l_v [5], *l_bhelp;

	/* the room's own block art: 32 x 22 cells (ArtPiece's values) */
	std::string lay_name;               // room_NAME
	std::vector<short> lay;
	bool lay_touched = false;           // painted since read: its png is written on saving
	void lay_load ();                   // from its object and piece
	void lay_piece ();                  // lay -> the piece in memory (cut)
	void lay_apply ();                  // and its object (made, moved, gone)
	void lay_sync ();                   // the object moved or went: lay follows

	struct Snap { std::vector<RoomObj> objs; std::vector<Baddie> bads; int bg, hdr1, sx, sy; std::string start; std::vector<short> lay; };
	std::vector<Snap> undo_s, redo_s;

	void build_panel (int x, int y, int w, int h);
	void load_lists ();
	void fill_object_list ();
	void fill_baddie_list ();
	void show_baddie ();
	void sync_controls ();              // selection -> controls
	void from_controls ();              // controls -> selection
	void apply_objects ();              // objs -> the design
	void apply_baddies ();              // bads -> the map room
	const Behaviour *behaviour (const std::string &name) const;
	int figure (const std::string &name) const;
public:
	int tool = 1;                       // 0 select 1 char 2 rect 3 pattern 4 zigzag 5 blocks 6 piece
	std::string piece;                  // the piece tool 6 puts
	int layer = 0;                      // 0 tiles 1 baddies
	int tile = 0, attr = 0x07, pw = 1, ph = 1;
	int sel = -1, bsel = -1;
	bool grid = true, solid = false;

	RoomEditor (int x, int y, int w, int h, const std::string &project_dir, const std::string &room);
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	bool autosave () const override { return true; }
	void activated () override;
	long long st_map = 0, st_rooms = 0;  // the files as last read or written
	std::string o_start; int o_sx = 0, o_sy = 0;   // the start as read
	void gfx_changed () override;
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return rooms_path; }
	int handle (int e) override;

	void snapshot ();
	void undo ();
	void redo ();
	void touch ();                      // the drawing or the baddies changed
	void select (int i);
	std::string design_note () const;  // " (draws X, shared by N rooms)" or ""
	void edit_line (int i);            // double click on the list: type the object
	bool apply_line (int i, const std::string &t);
	void bselect (int i);
	void set_tool (int t);
	void set_layer (int l);
	void pick (int cx, int cy);         // right click: tile and colour of a cell
	void add_object (const RoomObj &o);
	void paint_char (int cx, int cy);
	void paint_block (int qx, int qy, int button, bool shift, bool erase);   // a quarter of a cell
	bool blocks_ready ();               // tiles 152-167 are the ROM block graphics
	void put_piece (int cx, int cy);
	void save_piece ();                 // the room's block art as a piece of its own
	bool save_piece_as (const std::string &name);
	void fill_pieces ();
	void move_selected (int dx, int dy);
	void delete_selected ();
	void optimise ();                   // the same drawing in fewer bytes
	void add_baddie ();
	void delete_baddie ();
	void set_start_here ();
	bool is_start () const;
	void status_text (const std::string &s);
	void panel_redraw ();               // the tiles and the preview
	/* the piece of the tool (char / rect: the tile; pattern: W x H; zigzag:
	   the pair), cols x rows cells at X, Y, z pixels a Spectrum pixel */
	void draw_piece (int X, int Y, int z, int cols, int rows) const;
	void draw_art (const ArtPiece &a, int X, int Y, int z) const;
	/* for tests */
	void test_rect (int x, int y, int x2, int y2);
	void test_raise (int n) { raise_max (n); fill_baddie_list (); }   // --test: roomraisemax
	void test_baddie (const std::string &beh);
	int test_count () const { return (int) objs.size (); }
	void test_block (int qx, int qy, int c, int bright, int erase);
};
