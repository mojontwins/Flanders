/*
 * TOTETE Studio - mainwin.h
 * The main window: menu, toolbar, the project tree (left), the editors in
 * tabs (right), the build output (bottom) and a status bar.
 */
#pragma once
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Tree.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Tile.H>
#include <string>
#include <vector>
#include "projtree.h"
#include "editors.h"

class MainWindow : public Fl_Double_Window {
	Fl_Menu_Bar *menu;
	Fl_Group *toolbar;
	std::vector<Fl_Button *> tools;
	Fl_Tile *tile, *right;
	Fl_Tree *tree;
	Fl_Tabs *tabs;
	Fl_Group *welcome_tab;
	Fl_Box *welcome;
	OutputView *output;
	Fl_Box *status;
	std::string status_text, title_text;
	ProjectTree proj;
	bool run_after = false;

	void build_menu ();
	void build_toolbar ();
	void fill_tree ();
	void update_title ();
	void set_status (const std::string &s);

	Editor *find_editor (const std::string &id);
	Editor *open_item (Item *it);
	Editor *open_text (const std::string &path, int line = 0);
	void add_editor (Editor *e);
	bool close_editor (Editor *e);         // asks if dirty; false: cancelled
	void label_tab (Editor *e);

	static void tree_cb (Fl_Widget *, void *);
	static void tabs_cb (Fl_Widget *, void *);
	static void close_cb (Fl_Widget *, void *);

public:
	MainWindow (int w, int h);
	bool has_project () const { return !proj.dir.empty (); }
	bool open_project (const std::string &dir);
	bool close_project ();                 // false: cancelled
	void new_project ();
	void choose_project ();
	bool save_all ();
	void save_current ();
	void build (bool and_run);
	void run ();
	void settings ();
	void about ();
	void quit ();
	void relabel ();                       // the language changed
	void theme_changed ();
	void refresh_tree ();
	void test_open (const std::string &tree_path);
	void reindex ();
	Editor *current () { return dynamic_cast<Editor *> (tabs->value ()); }
	void saved (Editor *by);
	void errors_changed ();
	int handle (int e) override;
	void resize (int x, int y, int w, int h) override;
};
