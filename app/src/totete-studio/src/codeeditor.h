/*
 * TOTETE Studio - codeeditor.h
 * The text editor: syntax colours (highlight.h), completion (Ctrl+Space)
 * from the project's symbols (symbols.h), Go to definition (right click,
 * or F12), a find and replace bar (Ctrl+F, Ctrl+H; F3 / Shift+F3; regular
 * expressions, case, whole word; in the file or the project), Go to line
 * (Ctrl+G), the build's errors marked on their lines, and lines that keep
 * the indentation of the one above. The script (gfx/script.txt) has the
 * room of the cursor's section or clause beside it (scriptpreview.h).
 */
#pragma once
#include "editors.h"
#include "highlight.h"
#include <FL/Fl_Input.H>
#include <FL/Fl_Toggle_Button.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <set>
#include <map>
#include <functional>

/* hooks into the main window */
extern std::function<void (const std::string &file, int line)> g_open_location;
extern std::function<void (int kind, const std::string &line)> g_output;
extern std::function<void ()> g_output_clear;
std::map<std::string, std::set<int>> &build_errors ();   // file -> lines

class CodeEditor;
class CompletionPopup;
class ScriptPreview;

class CodeText : public Fl_Text_Editor {
	CodeEditor *owner;
public:
	CompletionPopup *popup = 0;
	CodeText (int x, int y, int w, int h, CodeEditor *o) : Fl_Text_Editor (x, y, w, h), owner (o) {}
	int handle (int e) override;
	std::string word_at (int pos, int *start = 0) const;
	std::string word_before_cursor () const;
};

class CodeEditor : public Editor {
	friend class CodeText;
	Fl_Text_Buffer *buf, *sbuf;
	CodeText *ed;
	Fl_Group *bar;
	Fl_Input *in_find, *in_repl;
	Fl_Toggle_Button *t_regex, *t_case, *t_word;
	Fl_Button *b_next, *b_prev, *b_repl, *b_all, *b_proj, *b_close;
	Fl_Box *b_info;
	std::string path;
	HlLang lang;
	bool modified = false, hooked = false;
	std::set<int> err_lines;
	ScriptPreview *spv = 0;             // gfx/script.txt: the room beside it
	int spv_line = -1;
	void follow_cursor (bool force = false);

	static void modify_cb (int, int, int, int, const char *, void *);
	static void restyle_cb (void *);
	void restyle ();
	void layout_bar ();
	bool find (bool forward, bool wrap_quiet = false);
	bool match_pattern (std::string &rx, bool &ok) const;
	void replace_one ();
	void replace_all ();
	void find_in_project ();
	void show_info (const std::string &s);
public:
	CodeEditor (int x, int y, int w, int h, const std::string &path);
	~CodeEditor ();
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	void theme_changed () override;
	void gfx_changed () override;
	void relabel () override;
	void goto_line (int line) override;
	const std::string &file () const override { return path; }
	void show_find (bool replace);
	void hide_find ();
	void complete ();
	void go_to_definition (const std::string &word);
	void context_menu ();
	void ask_line ();
	void errors_changed ();             // build_errors () changed
	void test_type (const std::string &s) { ed->insert (s.c_str ()); ed->take_focus (); follow_cursor (); }
	void test_preview_click (int cx, int cy, bool shift);   // as a click on cell cx, cy
	void test_find (const std::string &rx, bool project);
	int handle (int e) override;
	void resize (int x, int y, int w, int h) override;
};
