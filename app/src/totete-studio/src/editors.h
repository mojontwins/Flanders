/*
 * TOTETE Studio - editors.h
 * What opens in a tab: the base class, an image view (until the pixel
 * editor), a page for the editors still to come, and the build output.
 * The text editor is codeeditor.h; the configuration form configform.h.
 */
#pragma once
#include <FL/Fl_Group.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Text_Display.H>
#include <string>
#include <functional>
#include "projtree.h"

/* a file was written by someone else than its editor (the map editor
   rewriting the script...): open editors of it, unchanged, read it again */
extern std::function<void (const std::string &path)> g_file_changed;

class Editor : public Fl_Group {
public:
	std::string id;                     // what it shows: the same item opens the same tab
	std::string title;                  // the tab's name
	std::function<void (Editor *)> on_change;   // dirty / clean: the tab's label
	Editor (int x, int y, int w, int h) : Fl_Group (x, y, w, h) {}
	virtual bool dirty () const { return false; }
	virtual bool save () { return true; }
	virtual void reload () {}           // the file changed outside
	virtual void theme_changed () {}
	virtual void relabel () {}
	virtual void goto_line (int) {}
	virtual void gfx_changed () {}      // tiles.png or sprites.png was saved
	virtual bool autosave () const { return false; }   // saved on leaving it (shares files with others)
	virtual void activated () {}        // shown again: catch up with the files
	virtual const std::string &file () const { static std::string none; return none; }
};

class ImageView : public Editor {
	class Canvas;
	Canvas *canvas;
	std::string path;
	Fl_Widget *b_open, *b_reload, *note;
public:
	ImageView (int x, int y, int w, int h, const std::string &path);
	void reload () override;
	void theme_changed () override;
	void relabel () override;
	const std::string &file () const override { return path; }
};

/* "this editor comes in phase N": what it will be, and a way to the text */
class ComingSoon : public Editor {
	Fl_Widget *msg, *btn;
	std::string key;
	int phase;
public:
	std::function<void ()> open_text;
	ComingSoon (int x, int y, int w, int h, const std::string &what_key, int phase);
	void relabel () override;
};

/* "file:line:" or sccz80's "file" L:line in a line of output; and the
   file found from the project's folder */
bool parse_location (const std::string &l, std::string &file, int &line);
std::string resolve_location (const std::string &file, const std::string &base_dir);

/* the build output: coloured lines; a double click on "file:line" opens it */
class OutputView : public Fl_Text_Display {
	Fl_Text_Buffer *text, *style;
public:
	std::function<void (const std::string &file, int line)> on_open;
	std::string base_dir;               // for relative file names
	OutputView (int x, int y, int w, int h);
	void clear ();
	void add (int kind, const std::string &line);   // 0 info 1 warn 2 error 3 ok 4 dim
	void theme_changed ();
	int handle (int e) override;
};
