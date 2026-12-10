/*
 * TOTETE Studio - mainwin.cxx
 */
#include "mainwin.h"
#include "i18n.h"
#include "theme.h"
#include "settings.h"
#include "files.h"
#include "builder.h"
#include "newproject.h"
#include "codeeditor.h"
#include "configform.h"
#include "mapeditor.h"
#include "roomeditor.h"
#include "sfxeditor.h"
#include "storyeditor.h"
#include "musiceditor.h"
#include "pixeleditor.h"
#include "cpcpixeleditor.h"
#include "wyzeditor.h"
#include "helpwin.h"
#include "symbols.h"
#include "highlight.h"
#include <FL/Fl.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <filesystem>
#include <FL/Fl_Tree_Item.H>
#include <sstream>

#define MENU_H      26
#define TOOL_H      36
#define STATUS_H    24
#define TREE_W      260
#define OUT_H       170

/* a menu label: "/" and "&" mean something to Fl_Menu_ */
static std::string ml (const char *key) {
	std::string s = tr (key), o;
	for (char c : s) { if (c == '/' || c == '&' || c == '_' || c == '\\') o += '\\'; o += c; }
	return o;
}

MainWindow::MainWindow (int w, int h) : Fl_Double_Window (w, h) {
	menu = new Fl_Menu_Bar (0, 0, w, MENU_H);
	toolbar = new Fl_Group (0, MENU_H, w, TOOL_H);
	toolbar->box (FL_FLAT_BOX);
	for (int i = 0; i < 7; i ++) tools.push_back (new Fl_Button (0, MENU_H + 5, 10, 26));
	Fl_Box *tspace = new Fl_Box (w - 1, MENU_H, 1, TOOL_H);
	toolbar->resizable (tspace);
	toolbar->end ();

	int th = h - MENU_H - TOOL_H - STATUS_H;
	tile = new Fl_Tile (0, MENU_H + TOOL_H, w, th);
	tree = new Fl_Tree (0, MENU_H + TOOL_H, TREE_W, th);
	tree->showroot (1);
	tree->selectmode (FL_TREE_SELECT_SINGLE);
	tree->callback (tree_cb, this);
	tree->connectorstyle (FL_TREE_CONNECTOR_DOTTED);
	right = new Fl_Tile (TREE_W, MENU_H + TOOL_H, w - TREE_W, th);
	tabs = new ViewStack (TREE_W, MENU_H + TOOL_H, w - TREE_W, th - OUT_H);
	welcome_tab = new Fl_Group (tabs->cx (), tabs->cy (), tabs->cw (), tabs->ch ());
	welcome = new Fl_Box (tabs->cx () + 20, tabs->cy () + 20, tabs->cw () - 40, tabs->ch () - 40);
	welcome->align (FL_ALIGN_CENTER | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	welcome_tab->resizable (welcome);
	welcome_tab->end ();
	tabs->add_view (welcome_tab);
	tabs->end ();
	tabs->show_view (welcome_tab);
	output = new OutputView (TREE_W, MENU_H + TOOL_H + th - OUT_H, w - TREE_W, OUT_H);
	output->on_open = [this] (const std::string &f, int l) { open_text (f, l); };
	g_open_location = [this] (const std::string &f, int l) { open_text (f, l); };
	g_output = [this] (int k, const std::string &l) { output->add (k, l); };
	g_output_clear = [this] () { output->clear (); };
	g_file_changed = [this] (const std::string &path) {
		for (int i = 0; i < tabs->children (); i ++) {
			Editor *e = dynamic_cast<Editor *> (tabs->child (i));
			if (e && !e->dirty () && e->file () == path) e->reload ();
			if (e && ((path.size () > 4 && path.compare (path.size () - 4, 4, ".png") == 0) ||
			          base_name (path) == "sprites.txt")) e->gfx_changed ();
		}
		refresh_tree ();
	};
	right->resizable (tabs);              /* growing the window grows the view: */
	right->end ();
	tile->resizable (right);              /* the tree and the output keep their size */
	tile->end ();
	status = new Fl_Box (0, h - STATUS_H, w, STATUS_H);
	status->box (FL_FLAT_BOX);
	status->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	status->labelsize (12);
	resizable (tile);
	end ();
	callback ([] (Fl_Widget *, void *d) { ((MainWindow *) d)->quit (); }, this);
	size_range (640, 420);
	relabel ();
	theme_changed ();
}

/* ====================================================================== */
/* Labels, menus, toolbar                                                  */
/* ====================================================================== */

void MainWindow::build_menu () {
	menu->clear ();
	auto cb = [] (void (MainWindow::*f) ()) { return f; };
	(void) cb;
	struct E { const char *path; int sc; void (*f) (MainWindow *); int flags; };
	std::string file = ml ("menu.file"), edit = ml ("menu.edit"), bld = ml ("menu.build"), help = ml ("menu.help");
	auto add = [&] (const std::string &m, const char *key, int sc, Fl_Callback *f, int flags = 0) {
		menu->add ((m + "/" + ml (key)).c_str (), sc, f, this, flags);
	};
	add (file, "menu.new", FL_CTRL + 'n', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->new_project (); });
	add (file, "menu.open", FL_CTRL + 'o', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->choose_project (); });
	std::string rec = file + "/" + ml ("menu.recent");
	if (::settings ().recent.empty ()) menu->add ((rec + "/" + ml ("menu.none")).c_str (), 0, 0, 0, FL_MENU_INACTIVE);
	for (const std::string &r : ::settings ().recent) {
		std::string lab;
		for (char c : r) { if (c == '/' || c == '&' || c == '_' || c == '\\') lab += '\\'; lab += c; }
		menu->add ((rec + "/" + lab).c_str (), 0, [] (Fl_Widget *w, void *d) {
			Fl_Menu_Bar *m = (Fl_Menu_Bar *) w;
			const Fl_Menu_Item *it = m->mvalue ();
			if (it && it->label ()) {
				MainWindow *mw = (MainWindow *) d;
				std::string dir = it->label ();
				if (mw->close_project ()) mw->open_project (dir);
			}
		}, this);
	}
	add (file, "menu.close", 0, [] (Fl_Widget *, void *d) { ((MainWindow *) d)->close_project (); }, FL_MENU_DIVIDER);
	add (file, "menu.save", FL_CTRL + 's', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->save_current (); });
	add (file, "menu.save_all", FL_CTRL + FL_SHIFT + 's', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->save_all (); });
	add (file, "menu.close_view", FL_CTRL + 'w', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->close_current (); }, FL_MENU_DIVIDER);
	add (file, "menu.quit", FL_CTRL + 'q', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->quit (); });
	add (edit, "menu.settings", FL_CTRL + ',', [] (Fl_Widget *, void *d) { ((MainWindow *) d)->settings (); });
	add (bld, "menu.build", FL_F + 7, [] (Fl_Widget *, void *d) { ((MainWindow *) d)->build (false); });
	add (bld, "menu.run", FL_CTRL + FL_F + 5, [] (Fl_Widget *, void *d) { ((MainWindow *) d)->run (); });
	add (bld, "menu.build_run", FL_F + 5, [] (Fl_Widget *, void *d) { ((MainWindow *) d)->build (true); });
	add (help, "menu.manual", FL_F + 1, [] (Fl_Widget *, void *d) { ((MainWindow *) d)->manual (); });
	add (help, "menu.about", 0, [] (Fl_Widget *, void *d) { ((MainWindow *) d)->about (); });
}

void MainWindow::build_toolbar () {
	static const char *keys [] = { "tool.new", "tool.open", "tool.save", "tool.build", "tool.run", "tool.build_run", "tool.settings" };
	static const char *tips [] = { "tip.new", "tip.open", "tip.save", "tip.build", "tip.run", "tip.build_run", "tip.settings" };
	static Fl_Callback *cbs [] = {
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->new_project (); },
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->choose_project (); },
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->save_current (); },
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->build (false); },
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->run (); },
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->build (true); },
		[] (Fl_Widget *, void *d) { ((MainWindow *) d)->settings (); },
	};
	int x = 6;
	fl_font (FL_HELVETICA, 14);
	for (size_t i = 0; i < tools.size (); i ++) {
		Fl_Button *b = tools [i];
		b->label (tr (keys [i]));
		b->tooltip (tr (tips [i]));
		b->callback (cbs [i], this);
		b->labelsize (13);
		int bw = (int) fl_width (b->label ()) + 24;
		if (i == 3 || i == 6) x += 12;           /* groups: files | build | settings */
		b->resize (x, MENU_H + 5, bw, 26);
		x += bw + 4;
	}
	toolbar->redraw ();
}

void MainWindow::relabel () {
	build_menu ();
	build_toolbar ();
	welcome->label (tr (has_project () ? "welcome.project" : "welcome.text"));
	if (tabs->value () == welcome_tab) tabs->title (tr ("app.name"), has_project () ? proj.dir : "");
	for (int i = 0; i < tabs->children (); i ++) {
		Editor *e = dynamic_cast<Editor *> (tabs->child (i));
		if (e) e->relabel ();
	}
	if (has_project ()) fill_tree ();
	else { tree->clear (); tree->add ("-"); tree->clear_children (tree->root ()); tree->root_label (tr ("tree.no_project")); }
	update_title ();
	set_status (status_text);
	redraw ();
}

void MainWindow::theme_changed () {
	const Theme &T = theme ();
	tree->color (T.text_bg);
	tree->item_labelfgcolor (T.text_fg);
	tree->selection_color (T.sel);
	tree->connectorcolor (T.out_dim);
	tree->item_labelsize (::settings ().font_size - 1);
	if (has_project ()) fill_tree ();
	output->theme_changed ();
	tabs->theme_changed ();
	for (int i = 0; i < tabs->children (); i ++) {
		Editor *e = dynamic_cast<Editor *> (tabs->child (i));
		if (e) e->theme_changed ();
	}
	redraw ();
}

void MainWindow::update_title () {
	title_text = has_project () ? proj.name + " - " + tr ("app.name") : std::string (tr ("app.name"));
	label (title_text.c_str ());
}

void MainWindow::set_status (const std::string &s) {
	status_text = s;
	std::string t = "  " + (has_project () ? proj.dir : std::string (tr ("status.no_project")));
	if (!s.empty ()) t += "     " + s;
	status->copy_label (t.c_str ());
}

/* ====================================================================== */
/* The tree                                                                */
/* ====================================================================== */

void MainWindow::fill_tree () {
	/* keep which folders were open */
	std::vector<std::string> closed;
	for (Fl_Tree_Item *i = tree->first (); i; i = tree->next (i)) {
		char p [1024];
		if (i->has_children () && i->is_close () && tree->item_pathname (p, sizeof p, i) == 0) closed.push_back (p);
	}
	bool first = tree->first () == 0 || tree->first ()->children () == 0;
	proj.scan (proj.dir);
	tree->clear ();
	for (auto &e : proj.entries) {
		Fl_Tree_Item *it = tree->add (e.first.c_str ());
		if (it) it->user_data (e.second);
	}
	tree->root_label (proj.name.c_str ());
	for (Fl_Tree_Item *i = tree->first (); i; i = tree->next (i)) {
		char p [1024];
		if (!i->has_children ()) continue;
		if (tree->item_pathname (p, sizeof p, i) != 0) continue;
		bool c = false;
		for (auto &s : closed) if (s == p) c = true;
		/* at first, the engine and the plain files folded */
		if (first && i != tree->root () && (std::string (i->label ()) == tr ("tree.engine") || std::string (i->label ()) == tr ("tree.files") || std::string (i->label ()) == tr ("tree.backdrops") || std::string (i->label ()) == tr ("tree.designs")))
			c = true;
		if (c) i->close (); else i->open ();
	}
	for (int i = 0; i < tabs->children (); i ++) {
		Editor *e = dynamic_cast<Editor *> (tabs->child (i));
		if (e) mark_tree (e);
	}
	tree->redraw ();
}

void MainWindow::test_open (const std::string &path) {
	Fl_Tree_Item *it = tree->find_item (path.c_str ());
	if (!it) return;
	tree->select_only (it, 1);
}

void MainWindow::refresh_tree () { if (has_project ()) fill_tree (); }

void MainWindow::tree_cb (Fl_Widget *, void *d) {
	MainWindow *mw = (MainWindow *) d;
	Fl_Tree_Item *it = mw->tree->callback_item ();
	if (!it || mw->tree->callback_reason () != FL_TREE_REASON_SELECTED) return;
	Item *item = (Item *) it->user_data ();
	if (item) mw->open_item (item);
}

/* ====================================================================== */
/* Editors in tabs                                                         */
/* ====================================================================== */

Editor *MainWindow::find_editor (const std::string &id) {
	for (int i = 0; i < tabs->children (); i ++) {
		Editor *e = dynamic_cast<Editor *> (tabs->child (i));
		if (e && e->id == id) return e;
	}
	return 0;
}

void MainWindow::label_tab (Editor *e) {
	if (tabs->value () == e) tabs->title ((e->dirty () ? "* " : "") + e->title, e->file ());
	mark_tree (e);
}

/* what an item opens: the same id, the same editor (all the effects: one) */
static std::string item_id (const Item *it) {
	if (it->kind == IK_TEXT) return "text:" + it->path;
	if (it->kind == IK_SFX) return "sfx:" + it->path;
	if (it->kind == IK_STORY) return "story:" + it->path;
	return std::to_string (it->kind) + ":" + it->path + ":" + it->arg;
}

/* the tree entry of an editor: * in front while it has unsaved changes */
void MainWindow::mark_tree (Editor *e) {
	for (Fl_Tree_Item *i = tree->first (); i; i = tree->next (i)) {
		Item *it = (Item *) i->user_data ();
		if (!it) continue;
		if (item_id (it) != e->id) continue;
		if ((it->kind == IK_SFX || it->kind == IK_STORY) && !it->arg.empty ()) continue;
		std::string l = (e->dirty () ? "* " : "") + it->label;
		if (l != i->label ()) { i->label (l.c_str ()); tree->redraw (); }
	}
}

/* the map and room editors share map.txt and rooms.txt: leaving one saves
   it, and the one shown catches up with what the others saved */
void MainWindow::show_editor (Editor *e) {
	Editor *old = current ();
	if (old && old != e && old->autosave () && old->dirty ()) {
		if (old->save ()) { saved (old); refresh_tree (); }
		label_tab (old);
	}
	e->activated ();
	tabs->show_view (e);
	label_tab (e);
}

void MainWindow::add_editor (Editor *e) {
	e->on_change = [this] (Editor *ed) { label_tab (ed); };
	tabs->add_view (e);
	e->resize (tabs->cx (), tabs->cy (), tabs->cw (), tabs->ch ());
	show_editor (e);
}

[[maybe_unused]] static int line_where (const std::string &path, const std::string &first, const std::string &second) {
	int n = 0;
	for (const std::string &l : read_lines (path)) {
		n ++;
		std::istringstream in (l);
		std::string a, b, c;
		in >> a >> b >> c;
		if (a != first) continue;
		if (b == second || (isdigit ((unsigned char) b [0]) && c == second)) return n;
		/* rooms.txt: "room bg name" */
		if (second.rfind (b + " ", 0) == 0 && l.find (second) != std::string::npos) return n;
	}
	return 0;
}

Editor *MainWindow::open_text (const std::string &path, int line) {
	Editor *e = find_editor ("text:" + path);
	if (!e) {
		if (!file_exists (path)) {
			if (fl_choice ("%s", tr ("button.cancel"), tr ("button.create"), 0, trf ("msg.no_file", path).c_str ()) != 1) return 0;
			write_file (path, "");
		}
		e = new CodeEditor (tabs->cx (), tabs->cy (), tabs->cw (), tabs->ch (), path);
		e->id = "text:" + path;
		e->title = base_name (path);
		add_editor (e);
	}
	show_editor (e);
	if (line > 0) e->goto_line (line);
	return e;
}

Editor *MainWindow::open_item (Item *it) {
	std::string id = item_id (it);
	if (it->kind == IK_TEXT) return open_text (it->path);
	if (it->kind == IK_FOLDER) return 0;
	Editor *e = find_editor (id);
	if (e) {
		show_editor (e);
		if (it->kind == IK_SFX && !it->arg.empty ()) ((SfxEditor *) e)->select (it->arg);
		if (it->kind == IK_STORY && !it->arg.empty ()) ((StoryEditor *) e)->select (it->arg);
		return e;
	}
	int x = tabs->cx (), y = tabs->cy (), w = tabs->cw (), h = tabs->ch ();
	if (it->kind == IK_CONFIG) {
		std::string def = join (proj.dir, "engine/config.def");
		if (!file_exists (def)) def = join (totete_dir (), "engine/config.def");
		ConfigEditor *c = new ConfigEditor (x, y, w, h, it->path, def);
		std::string path = it->path;
		c->open_text = [this, path] () { open_text (path); };
		e = c;
		e->title = it->label;
	} else if (it->kind == IK_MAP) {
		MapEditor *m = new MapEditor (x, y, w, h, proj.dir);
		m->open_room = [this] (const std::string &room) {
			for (Fl_Tree_Item *i = tree->first (); i; i = tree->next (i)) {
				Item *t = (Item *) i->user_data ();
				if (t && t->kind == IK_ROOM && t->arg == room) { open_item (t); return; }
			}
		};
		e = m;
		e->title = it->label;
	} else if (it->kind == IK_ROOM || it->kind == IK_BACKDROP) {
		RoomEditor *r = new RoomEditor (x, y, w, h, proj.dir, it->arg);
		e = r;
		e->title = it->label + r->design_note ();
	} else if (it->kind == IK_IMAGE) {
		if (project_is_cpc (proj.dir)) e = new CpcPixelEditor (x, y, w, h, it->path, proj.dir);
		else e = new PixelEditor (x, y, w, h, it->path);
		e->title = it->label;
	} else if (it->kind == IK_SFX) {
		SfxEditor *f = new SfxEditor (x, y, w, h, proj.dir);
		if (!it->arg.empty ()) f->select (it->arg);
		e = f;
		e->title = tr ("tree.sfx");
	} else if (it->kind == IK_STORY) {
		StoryEditor *s = new StoryEditor (x, y, w, h, proj.dir);
		if (!it->arg.empty ()) s->select (it->arg);
		e = s;
		e->title = tr ("tree.stories");
	} else if (it->kind == IK_MUSIC) {
		if (project_is_cpc (proj.dir)) e = new WyzEditor (x, y, w, h, it->path);
		else e = new MusicEditor (x, y, w, h, it->path);
		e->title = it->label;
	} else return 0;
	e->id = id;
	add_editor (e);
	return e;
}

bool MainWindow::close_editor (Editor *e) {
	if (e->dirty ()) {
		int r = fl_choice ("%s", tr ("button.cancel"), tr ("button.save"), tr ("button.discard"), trf ("msg.save_changes", e->title).c_str ());
		if (r == 0) return false;
		if (r == 1 && !e->save ()) return false;
	}
	bool refresh = e->file ().find ("map.txt") != std::string::npos || e->file ().find ("rooms.txt") != std::string::npos ||
	               e->file ().find ("sfx.txt") != std::string::npos || e->file ().find ("stories.txt") != std::string::npos;
	if (tabs->value () == e) tabs->show_view (welcome_tab);
	tabs->remove (e);
	Fl::delete_widget (e);
	relabel_welcome ();
	tabs->redraw ();
	if (refresh) refresh_tree ();
	return true;
}

void MainWindow::close_current () {
	Editor *e = current ();
	if (e) close_editor (e);
}

void MainWindow::relabel_welcome () {
	if (tabs->value () == welcome_tab) tabs->title (tr ("app.name"), has_project () ? proj.dir : "");
}

/* ====================================================================== */
/* Projects                                                                */
/* ====================================================================== */

bool MainWindow::open_project (const std::string &dir) {
	if (!file_exists (join (dir, "config.h"))) {
		fl_alert ("%s", trf ("msg.not_project", dir).c_str ());
		return false;
	}
	proj.dir = dir;
	settings_add_recent (dir);
	output->base_dir = dir;
	output->clear ();
	output->add (4, trf ("out.opened", dir));
	if (!dir_exists (join (dir, "engine"))) output->add (1, tr ("out.no_engine_copy"));
	reindex ();
	relabel ();
	set_status ("");
	return true;
}

/* the symbols for completion and Go to definition */
void MainWindow::reindex () {
	if (!has_project ()) { project_index ().clear (); return; }
	std::string eng = join (proj.dir, "engine");
	if (!dir_exists (eng)) eng = join (totete_dir (), "engine");
	project_index ().scan (proj.dir, eng);
}

/* after a save: other tabs showing that file, unchanged, read it again */
void MainWindow::saved (Editor *by) {
	for (int i = 0; i < tabs->children (); i ++) {
		Editor *e = dynamic_cast<Editor *> (tabs->child (i));
		if (e && e != by && !e->dirty () && !e->file ().empty () && e->file () == by->file ()) e->reload ();
	}
}

bool MainWindow::close_project () {
	for (;;) {
		Editor *e = 0;
		for (int i = 0; i < tabs->children () && !e; i ++) e = dynamic_cast<Editor *> (tabs->child (i));
		if (!e) break;
		if (!close_editor (e)) return false;
	}
	proj = ProjectTree ();
	output->clear ();
	relabel ();
	set_status ("");
	return true;
}

void MainWindow::choose_project () {
	Fl_Native_File_Chooser fc;
	fc.type (Fl_Native_File_Chooser::BROWSE_DIRECTORY);
	fc.title (tr ("dlg.open_project"));
	/* starts where the last project opened is (its folder), or, the first
	   time, in TOTETE's own folder (examples/ is there) */
	std::string start;
	for (const std::string &r : ::settings ().recent) {
		std::string up = std::filesystem::path (r).parent_path ().string ();
		if (!up.empty () && std::filesystem::is_directory (up)) { start = up; break; }
	}
	if (start.empty ()) start = totete_dir ();
	if (!start.empty ()) fc.directory (start.c_str ());
	if (fc.show () != 0) return;
	std::string dir = fc.filename ();
	if (close_project ()) open_project (dir);
}

void MainWindow::new_project () {
	std::string dir = new_project_dialog ();
	if (dir.empty ()) return;
	if (close_project ()) open_project (dir);
}

bool MainWindow::save_all () {
	bool ok = true, refresh = false;
	for (int i = 0; i < tabs->children (); i ++) {
		Editor *e = dynamic_cast<Editor *> (tabs->child (i));
		if (!e || !e->dirty ()) continue;
		const std::string &f = e->file ();
		if (f.find ("map.txt") != std::string::npos || f.find ("rooms.txt") != std::string::npos ||
		    f.find ("sfx.txt") != std::string::npos || f.find ("stories.txt") != std::string::npos) refresh = true;
		if (!e->save ()) ok = false;
		else saved (e);
	}
	if (refresh) refresh_tree ();
	reindex ();
	return ok;
}

void MainWindow::save_current () {
	Editor *e = dynamic_cast<Editor *> (tabs->value ());
	if (!e) return;
	bool refresh = e->dirty () && (e->file ().find ("map.txt") != std::string::npos ||
		e->file ().find ("rooms.txt") != std::string::npos || e->file ().find ("sfx.txt") != std::string::npos || e->file ().find ("stories.txt") != std::string::npos);
	if (e->save ()) saved (e);
	if (refresh) refresh_tree ();
	reindex ();
}

/* ====================================================================== */
/* Build and run                                                           */
/* ====================================================================== */

void MainWindow::build (bool and_run) {
	if (!has_project ()) { fl_message ("%s", tr ("msg.open_first")); return; }
	if (build_busy ()) return;
	if (!save_all ()) return;
	output->clear ();
	build_errors ().clear ();
	errors_changed ();
	output->add (4, trf ("out.building", proj.name));
	set_status (tr ("status.building"));
	run_after = and_run;
	build_start (proj.dir, BUILD_ALL,
		[this] (int kind, const std::string &l) {
			/* compiler errors and warnings coloured; the places remembered */
			std::string low = l, f;
			for (char &c : low) c = (char) tolower ((unsigned char) c);
			if (kind == 0 && low.find ("error") != std::string::npos) kind = 2;
			else if (kind == 0 && low.find ("warning") != std::string::npos) kind = 1;
			int line;
			if (kind == 2 && parse_location (l, f, line)) {
				f = resolve_location (f, proj.dir);
				if (!f.empty ()) build_errors () [f].insert (line);
			}
			output->add (kind, l);
		},
		[this] (const BuildResult &r) {
			errors_changed ();
			if (r.ok) {
				output->add (3, tr ("out.build_ok"));
				set_status (trf ("status.built", std::to_string (r.bytes_left)));
				if (run_after) run ();
				reindex ();
			} else {
				std::string f;
				int line;
				if (parse_location (r.error, f, line)) {
					f = resolve_location (f, proj.dir);
					if (!f.empty ()) build_errors () [f].insert (line);
				}
				output->add (2, r.error);
				set_status (tr ("status.failed"));
			}
		});
}

void MainWindow::errors_changed () {
	for (int i = 0; i < tabs->children (); i ++) {
		CodeEditor *c = dynamic_cast<CodeEditor *> (tabs->child (i));
		if (c) c->errors_changed ();
	}
}

void MainWindow::run () {
	if (!has_project ()) { fl_message ("%s", tr ("msg.open_first")); return; }
	std::string tap = join (proj.dir, project_is_cpc (proj.dir) ? "build/game.sna" : "build/game.tap");
	if (!file_exists (tap)) { build (true); return; }
	output->add (4, trf ("out.running", tap));
	open_with_system (tap);
}

/* ====================================================================== */
/* The rest                                                                */
/* ====================================================================== */

void MainWindow::settings () {
	std::string lang = ::settings ().language;
	bool dark = ::settings ().dark;
	int font = ::settings ().font_size;
	std::string face = ::settings ().editor_font;
	if (!settings_dialog ()) return;
	if (::settings ().language != lang) { i18n_load (::settings ().language); relabel (); }
	if (::settings ().dark != dark || ::settings ().font_size != font || ::settings ().editor_font != face) { theme_apply (::settings ().dark); theme_changed (); }
}

void MainWindow::manual () {
	Editor *e = current ();
	std::string sec = "start";
	if (dynamic_cast<ConfigEditor *> (e)) sec = "config";
	else if (dynamic_cast<MapEditor *> (e)) sec = "map";
	else if (dynamic_cast<RoomEditor *> (e)) sec = "rooms";
	else if (dynamic_cast<SfxEditor *> (e)) sec = "sfx";
	else if (dynamic_cast<StoryEditor *> (e)) sec = "stories";
	else if (dynamic_cast<MusicEditor *> (e)) sec = "music";
	else if (dynamic_cast<PixelEditor *> (e)) sec = "pixels";
	else if (dynamic_cast<CpcPixelEditor *> (e) || dynamic_cast<WyzEditor *> (e)) sec = "cpc";
	else if (e) {
		std::string f = base_name (e->file ());
		if (f == "script.txt") sec = "script";
		else if (f == "palette.txt") sec = "cpc";
		else if (f == "sprites.txt" || f == "list.txt") sec = "baddies";
		else if (f == "map.txt") sec = "map";
		else if (f == "sfx.txt") sec = "sfx";
		else if (f == "stories.txt") sec = "stories";
		else if (f == "config.h") sec = "config";
		else if (e->file ().find ("/engine/") != std::string::npos || e->file ().find ("\\engine\\") != std::string::npos) sec = "api";
		else if (f.size () > 2 && f.compare (f.size () - 2, 2, ".h") == 0) sec = "code";
		else if (f == "rooms.txt") sec = "rooms";
	}
	show_manual (sec);
}

void MainWindow::about () {
	fl_message_title (tr ("menu.about"));
	fl_message ("%s", tr ("about.text"));
}

void MainWindow::quit () {
	if (!close_project ()) return;
	::settings ().win_x = x (); ::settings ().win_y = y ();
	::settings ().win_w = w (); ::settings ().win_h = h ();
	settings_save ();
	hide ();
}

int MainWindow::handle (int e) {
	return Fl_Double_Window::handle (e);
}

void MainWindow::resize (int X, int Y, int W, int H) {
	Fl_Double_Window::resize (X, Y, W, H);
}

/* ====================================================================== */
/* The right side                                                          */
/* ====================================================================== */

ViewStack::ViewStack (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H) {
	head = new Fl_Box (X, Y, W, 24);
	head->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
	head->labelfont (FL_HELVETICA_BOLD);
	head->labelsize (16);
	head->box (FL_FLAT_BOX);
	sub = new Fl_Box (X, Y + 24, W, HEAD_H - 24);
	sub->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
	sub->labelsize (11);
	sub->box (FL_FLAT_BOX);
	end ();
}

void ViewStack::add_view (Fl_Widget *v) {
	add (v);
	v->hide ();
	/* the view takes the room under the title when the window resizes */
	resizable (v);
}

void ViewStack::show_view (Fl_Widget *v) {
	for (int i = 0; i < children (); i ++) {
		Fl_Widget *c = child (i);
		if (c == head || c == sub) continue;
		if (c == v) { c->resize (cx (), cy (), cw (), ch ()); c->show (); }
		else c->hide ();
	}
	cur = v;
	resizable (v);
	redraw ();
}

void ViewStack::title (const std::string &main, const std::string &small) {
	t1 = "  " + main;
	t2 = "    " + small;
	head->copy_label (t1.c_str ());
	sub->copy_label (t2.c_str ());
	head->redraw (); sub->redraw ();
}

void ViewStack::theme_changed () {
	sub->labelcolor (theme ().out_dim);
	redraw ();
}
