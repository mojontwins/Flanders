/*
 * TOTETE Studio - storyeditor.h
 * gfx/stories.txt: the game's stories (cutscenes, title, endings), the
 * screens they draw and the figures they move (stc.c has the format).
 *
 * Left: the stories, screens and figures; which story is the title, the
 *   end of a won game, game over.
 * Middle: the screen as the Spectrum shows it after the chosen step
 *   (the steps are run here as the engine runs them); Play runs the story
 *   at its real speed (a click or a key where it waits for one).
 * Right, a story: its steps (add from a menu, edit the line, up, down,
 *   delete). A screen: the tiles, INK / PAPER / BRIGHT, paint with the
 *   left button, take a cell with the right one, erase with Shift;
 *   Import PNG (each cell becomes a tile; cells no tile has go into free
 *   tiles of tiles.png); Ctrl + drag cuts a figure out of it. A figure:
 *   paint it the same way (one cut from a screen paints that screen); its
 *   size or place; Own cells makes a cut figure a block of its own.
 *   Ctrl + Z / Ctrl + Y (Ctrl + Shift + Z) undo and redo.
 *   Blocks: a screen painted in 4 x 4 pixels with the ROM block graphics
 *   (tiles 152-167, CHR$ 128-143); a cell keeps two colours, and a third
 *   one takes the place of the one fewer quarters have.
 * Bottom: Check builds the stories with the tools and says their bytes.
 */
#pragma once
#include "editors.h"
#include "rooms.h"
#include <vector>

struct StItem {                         // a block of stories.txt
	int kind = 0;                       // 0 story, 1 screen, 2 figure (a block), 3 figure from (one line)
	std::string name, header;           // header: its first line
	std::vector<std::string> pre;       // comments before it
	std::vector<std::string> lines;     // its lines up to "end" (not included)
};

struct StCells {                        // a screen as cells
	int tile [24][32], attr [24][32];   // tile -1: nothing
	void clear () { for (int y = 0; y < 24; y ++) for (int x = 0; x < 32; x ++) { tile [y][x] = -1; attr [y][x] = 7; } }
};

class StCanvas;
class StPicker;
class Fl_Hold_Browser;
class Fl_Input;
class Fl_Choice;
class Fl_Button;
class Fl_Box;
class Fl_Menu_Button;
class Fl_Check_Button;
class Fl_Spinner;

class StoryEditor : public Editor {
	friend class StCanvas;
	friend class StPicker;
	std::string dir, path;
	std::vector<std::string> head;      // comments and the directives' lines before the first block
	std::string d_title, d_won, d_over; // the directives
	std::vector<StItem> items;
	RoomSet tileset;                    // tiles.png
	int lives = 5;                      // config.h LIVES (for lives / bylives)
	int cur = -1, step = -1;
	bool modified = false;
	/* the picture */
	StCells scr;
	int border = 0;
	/* a screen being painted */
	int tile = 64, attr = 0x47;
	int sel_x0 = -1, sel_y0 = -1, sel_x1 = -1, sel_y1 = -1;
	/* playing */
	bool playing = false;
	int pl_step = 0, pl_wait = 0, pl_char = -1, pl_key = 0;
	int pl_mr = 0, pl_mc = 0;           // a figure on its way
	/* undo: whole blocks, by name */
	struct Snap { std::string name, header; std::vector<std::string> lines; };
	std::vector<Snap> undo_s, redo_s;
	std::vector<std::pair<int, int>> pl_stack;   // (item, step) of called stories
	int pl_item = -1;

	Fl_Hold_Browser *list, *steps;
	Fl_Button *b_enter, *b_fsize, *b_fown;
	Fl_Button *b_new_story, *b_new_screen, *b_ren, *b_del, *b_up, *b_down, *b_sdel, *b_play, *b_png, *b_check, *b_sup, *b_sdown;
	Fl_Menu_Button *m_add;
	Fl_Choice *c_title, *c_won, *c_over;
	Fl_Input *in_step;
	Fl_Box *l_help, *l_info, *l_dir;
	Fl_Choice *c_ink, *c_paper;
	Fl_Check_Button *k_bright, *k_flash, *k_blocks;
	bool blocks = false;
	StCanvas *canvas;
	StPicker *picker;

	void parse ();
	std::string text () const;
	void fill_list ();
	void fill_steps ();
	void show_item ();
	void changed ();
	void refresh ();                    // the picture for cur / step
	void run_steps (int item, int upto, int depth);
	void exec (const std::string &line, int depth, bool instant);
	void screen_cells (const std::string &name, StCells &c, bool *bad = nullptr);
	void png_cells (const std::string &file, StCells &c, bool *bad);
	void store_screen ();               // the cells of the screen being painted -> its lines
	void store_cells (int item, const StCells &c);   // cells -> a screen's lines
	void push_undo (int item);
	void undo (bool redo);
	void figure_cells (const std::string &name, int &w, int &h, std::vector<int> &t, std::vector<int> &a);
	int find (int kind, const std::string &name) const;
	void play_tick ();
	static void play_cb (void *d);
	void put_text (int r, int c, int a, const std::string &s, int n = -1);
public:
	StoryEditor (int x, int y, int w, int h, const std::string &project_dir);
	~StoryEditor ();
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	void relabel () override;
	void theme_changed () override;
	void gfx_changed () override;
	const std::string &file () const override { return path; }
	int handle (int e) override;
	void select (const std::string &name);
	void add_item (int kind);
	void rename_item ();
	void delete_item ();
	void move_item (int d);
	void add_step (const char *tmpl);
	void step_op (int op);              // 0 delete 1 up 2 down
	void step_edited ();
	void play ();
	void stop ();
	void import_png (const std::string &file = "");   // "": ask for it
	void check ();
	void paint (int cx, int cy, int button, bool shift);
	void cut_figure ();
	void paint_block (int qx, int qy, int button, bool shift);   // a quarter of a cell (64 x 48)
	bool blocks_ready ();
	void test_block (int qx, int qy, int c, int bright);   // --test: paint a quarter in blocks mode               // tiles 152-167 are the block graphics (or put them there)
	void begin_stroke ();               // before painting: an undo step
	void fig_size ();
	void fig_own ();
};
