/*
 * TOTETE Studio - wyzeditor.h
 * An Amstrad CPC game's title song: sound/title.wyz, a WYZ Tracker 2.0
 * song (composed there). Import one, see what the game gets from it (the
 * converter's .mus), remove it. The game plays it on the title screen.
 */
#pragma once
#include "editors.h"

class Fl_Box;
class Fl_Button;

class WyzEditor : public Editor {
	std::string path;
	Fl_Box *l_head, *l_info, *l_help;
	Fl_Button *b_import, *b_remove;
	std::string info;
public:
	WyzEditor (int x, int y, int w, int h, const std::string &path);
	bool dirty () const override { return false; }
	bool save () override { return true; }
	void reload () override;
	void relabel () override;
	void theme_changed () override { redraw (); }
	const std::string &file () const override { return path; }
	void import_file (const std::string &from);
	void remove_song ();
};
