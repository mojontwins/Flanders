/*
 * TOTETE Studio - editors.h
 * What opens in a tab: the text editor (phase 2: plain; phase 3 adds
 * highlighting, completion, search), an image view (until the pixel
 * editor), and a page for the editors still to come.
 */
#pragma once
#include <FL/Fl_Group.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Text_Display.H>
#include <string>
#include <functional>
#include "projtree.h"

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
	virtual const std::string &file () const { static std::string none; return none; }
};

class TextEditor : public Editor {
	Fl_Text_Buffer *buf;
	Fl_Text_Editor *ed;
	std::string path;
	bool modified = false, hooked = false;
	static void modify_cb (int, int, int, int, const char *, void *);
public:
	TextEditor (int x, int y, int w, int h, const std::string &path);
	~TextEditor ();
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	void theme_changed () override;
	void goto_line (int line) override;
	const std::string &file () const override { return path; }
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
