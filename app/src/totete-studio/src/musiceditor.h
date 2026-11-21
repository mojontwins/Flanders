/*
 * TOTETE Studio - musiceditor.h
 * The title song, sound/title.txt: Beeptune's tracker, built in. Two
 * channels, patterns of up to 128 rows, the order list and its loop
 * point; it sounds exactly as the game's player (song_render).
 *
 * Keys (as in Beeptune): Z S X D C V G B H N J M, Q 2 W 3 E R 5 T 6 Y 7 U,
 * I 9 O 0 P: notes; 1: off; Del / Backspace: hold; + / -: octave;
 * Ctrl+Up / Down: transpose (Shift: an octave); Ctrl+Left / Right:
 * patterns; Ctrl+C / V: copy / paste a pattern; Ins: the pattern into
 * the order list; Ctrl+Del: out of it; F5 song, F6 / Space pattern,
 * F7 from the order entry, F8 / Esc stop; Ctrl+Z / Y undo / redo.
 */
#pragma once
#include "editors.h"
#include <memory>
#include <vector>
extern "C" {
#include "vendor/beeptune/song.h"
}

class TrackerGrid;
class Fl_Hold_Browser;
class Fl_Spinner;
class Fl_Button;
class Fl_Box;
class Fl_Check_Button;

class MusicEditor : public Editor {
	friend class TrackerGrid;
	std::string path;
	std::vector<std::string> head;      // the comments at the top of the file
	std::unique_ptr<Song> song;
	bool exists = false, modified = false;
	std::vector<std::unique_ptr<Song>> undo_s, redo_s;
	std::unique_ptr<Pattern> clip;
	/* playback */
	bool playing = false;
	double play_t0 = 0;
	size_t play_n = 0;
	RowPos *play_rows = 0;
	int play_nrows = 0;

	TrackerGrid *grid;
	Fl_Group *panel, *none;
	Fl_Box *none_msg, *info, *keys, *l_song, *l_pats, *l_ord;
	Fl_Button *b_create, *b_remove;
	Fl_Spinner *s_speed, *s_loop, *s_oct, *s_step, *s_rows;
	Fl_Hold_Browser *pats, *ord;
	Fl_Button *b_pnew, *b_pclone, *b_pdel, *b_oins, *b_odel, *b_oup, *b_odown, *b_oset, *b_oloop;
	Fl_Button *b_song, *b_pat, *b_from, *b_stop;
	Fl_Check_Button *k_loop, *k_follow;
	void build (int x, int y, int w, int h);
	void refresh ();                    // the song -> the panel
	static void tick (void *);
public:
	int cur_pat = 0, cur_row = 0, cur_ch = 0, cur_ord = 0, scroll = 0;
	int octave = 4, edit_step = 1, play_idx = -1;

	MusicEditor (int x, int y, int w, int h, const std::string &path);
	~MusicEditor ();
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return path; }

	Pattern &pat () { return song->pat [cur_pat]; }
	void clamp ();
	void changed ();
	void snapshot ();
	void undo ();
	void redo ();
	void set_note (int code);
	void transpose (int d);
	void preview (int code, int ch);
	void set_rows (int rows);
	void new_pattern (bool clone);
	void delete_pattern ();
	void order_insert ();
	void order_delete ();
	void order_move (int d);
	void play (int only_pat, int from_ord);
	void stop ();
	bool key (int k, int state);
	void create_song ();
	void remove_song ();
	/* for tests */
	void test_keys (const std::string &s);
};
