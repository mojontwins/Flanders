/*
 * TOTETE Studio - sfxeditor.h
 * The sound effects of sound/sfx.txt (sfx_player's format): the list of
 * effects (their order is their number; the engine needs those in
 * engine/sound/required.txt), and the steps of the chosen one: tone,
 * noise or rest, frames, pitch (the player's period, shown in Hz),
 * slide; its priority. Play (Space) sounds it exactly as the player
 * does, with the share of each frame the game leaves idle; the picture
 * shows its pitch over time.
 */
#pragma once
#include "editors.h"
#include <vector>

struct SfxStepE { int kind = 0, frames = 4, period = 60, slide = 0, vol = 15, vslide = 0; };   // kind: 0 tone 1 noise 2 rest; vol: CPC
struct SfxE { std::string name; int prio = 1; std::vector<SfxStepE> steps; };

class Fl_Hold_Browser;
class Fl_Spinner;
class Fl_Scroll;
class Fl_Box;
class Fl_Button;
class SfxGraph;

class SfxEditor : public Editor {
	friend class SfxGraph;
	std::string dir, path, req_path;
	bool cpc = false;                   // an Amstrad CPC game: the WYZ player's effects
	std::vector<std::string> head;      // the comments before the first effect
	std::vector<SfxE> fx;
	std::vector<std::string> required;
	int cur = -1;
	bool modified = false;
	Fl_Hold_Browser *list;
	Fl_Button *b_add, *b_dup, *b_ren, *b_del, *b_up, *b_down, *b_play, *b_addstep;
	Fl_Spinner *s_prio, *s_idle;
	Fl_Box *l_name, *l_info, *l_head;
	Fl_Scroll *steps;
	SfxGraph *graph;
	std::vector<std::vector<Fl_Widget *>> rows;
	void fill_list ();
	void show_effect ();
	void build_rows ();
	void changed ();
	void parse ();
public:
	SfxEditor (int x, int y, int w, int h, const std::string &project_dir);
	~SfxEditor ();
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return path; }
	int handle (int e) override;
	void select (const std::string &name);
	void play ();
	void step_changed (int row);
	void step_op (int row, int op);     // 0 delete 1 up 2 down
	void add_effect (bool copy);
	void rename_effect ();
	void delete_effect ();
	void move_effect (int d);
	void add_step ();
};
