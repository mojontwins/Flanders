/*
 * TOTETE Studio - testdrive.cxx
 * --test "cmd;cmd;...": drives the window for automatic checks.
 *   open:TREE/PATH   select a tree entry (opens it)
 *   build            build (and wait for it: waitbuild)
 *   waitbuild        until the build ends
 *   lang:CODE  theme:dark|light
 *   wait:SECONDS     shot:FILE.png (the screen, with ImageMagick)
 *   newproj:DIR[,S]  a new game in DIR from examples/S (demo)
 *   (and the editors' own: see below)
 *   type:TEXT complete gotodef:WORD goto:LINE find:RX findproj:RX save
 *   storyplay storycheck storysel:NAME storypaint:CX,CY storyblocks:QX,QY,COLOUR[,BRIGHT] (COLOUR 8-15: the right button's)
 *   storyzoom:N storygrid[:0] storypos:CX,CY storynewfig:NAME storyfigsize:W,H[,X,Y] (the stories editor)
 *   roomblock:QX,QY,COLOUR[,BRIGHT[,ERASE]] roompiece:NAME,CX,CY roomsavepiece:NAME (block art in a room)
 *   quit
 */
#include "mainwin.h"
#include "builder.h"
#include "settings.h"
#include "theme.h"
#include "i18n.h"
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
#include <FL/Fl.H>
#include <sstream>
#include <vector>
#include <cstdlib>

static std::vector<std::string> cmds;
static size_t pc;
static MainWindow *W;

static void step (void *) {
	while (pc < cmds.size ()) {
		std::string c = cmds [pc ++], a;
		size_t k = c.find (':');
		if (k != std::string::npos) { a = c.substr (k + 1); c = c.substr (0, k); }
		if (c == "open") W->test_open (a);
		else if (c == "build") W->build (false);
		else if (c == "waitbuild") { if (build_busy ()) { pc --; Fl::repeat_timeout (0.2, step); return; } }
		else if (c == "lang") { settings ().language = a; i18n_load (a); W->relabel (); }
		else if (c == "theme") { settings ().dark = a == "dark"; theme_apply (settings ().dark); W->theme_changed (); }
		else if (c == "wait") { Fl::add_timeout (atof (a.c_str ()), step); return; }
		else if (c == "shot") {
			Fl::flush ();
			std::string cmd = "import -window root \"" + a + "\"";
			if (system (cmd.c_str ())) {}
		}
		else if (c == "newproj") {
			std::string err;
			/* newproj:DIR or newproj:DIR,STARTER */
			std::string d = a, st = "demo";
			size_t cm = a.find (',');
			if (cm != std::string::npos) { d = a.substr (0, cm); st = a.substr (cm + 1); }
			if (create_project (d, st, err)) { W->close_project (); W->open_project (d); }
			else printf ("newproj: %s\n", err.c_str ());
		}
		else if (c == "configscroll") { ConfigEditor *e = dynamic_cast<ConfigEditor *> (W->current ()); if (e) e->test_scroll (atoi (a.c_str ())); }
		else if (c == "settings") Fl::add_timeout (0.01, [] (void *) { W->settings (); });
		else if (c == "newdialog") Fl::add_timeout (0.01, [] (void *) { W->new_project (); });
		else if (c == "closedialog") { if (Fl::modal ()) Fl::modal ()->hide (); }
		else if (c == "type") { CodeEditor *e = dynamic_cast<CodeEditor *> (W->current ()); if (e) e->test_type (a); }
		else if (c == "complete") { CodeEditor *e = dynamic_cast<CodeEditor *> (W->current ()); if (e) e->complete (); }
		else if (c == "gotodef") { CodeEditor *e = dynamic_cast<CodeEditor *> (W->current ()); if (e) e->go_to_definition (a); }
		else if (c == "goto") { Editor *e = W->current (); if (e) e->goto_line (atoi (a.c_str ())); }
		else if (c == "find") { CodeEditor *e = dynamic_cast<CodeEditor *> (W->current ()); if (e) e->test_find (a, false); }
		else if (c == "findproj") { CodeEditor *e = dynamic_cast<CodeEditor *> (W->current ()); if (e) e->test_find (a, true); }
		else if (c == "spvclick") { CodeEditor *e = dynamic_cast<CodeEditor *> (W->current ()); int a1, b1, c1 = 0; if (e && sscanf (a.c_str (), "%d,%d,%d", &a1, &b1, &c1) >= 2) e->test_preview_click (a1, b1, c1 != 0); }
		else if (c == "save") W->save_current ();
		else if (c == "storyplay") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->play (); }
		else if (c == "storypng") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->import_png (a); }
		else if (c == "storysel") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->select (a); }
		else if (c == "storypaint") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); int a1, b1; if (e && sscanf (a.c_str (), "%d,%d", &a1, &b1) == 2) { e->begin_stroke (); e->paint (a1, b1, 1, false); } }
		else if (c == "storyblocks") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); int a1, b1, c1, d1 = 0; if (e && sscanf (a.c_str (), "%d,%d,%d,%d", &a1, &b1, &c1, &d1) >= 3) e->test_block (a1, b1, c1, d1); }
		else if (c == "storyzoom") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->set_zoom (atoi (a.c_str ())); }
		else if (c == "storypos") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); int a1, b1;
			if (e && sscanf (a.c_str (), "%d,%d", &a1, &b1) == 2) e->show_pos (a1, b1, a1 * 2, b1 * 2); }
		else if (c == "storygrid") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->set_grid (a != "0"); }
		else if (c == "storynewfig") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->add_item (2, a); }
		else if (c == "storyfigsize") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); int a1, b1, c1 = 0, d1 = 0;
			if (e && sscanf (a.c_str (), "%d,%d,%d,%d", &a1, &b1, &c1, &d1) >= 2) e->test_fig_size (a1, b1, c1, d1); }
		else if (c == "storycheck") { StoryEditor *e = dynamic_cast<StoryEditor *> (W->current ()); if (e) e->check (); }
		else if (c == "key") {                  /* key:z or key:ctrl+z, as if typed (focus first, then shortcuts) */
			int st = 0;
			std::string k = a;
			if (k.rfind ("ctrl+", 0) == 0) { st = FL_CTRL; k = k.substr (5); }
			Fl::e_keysym = k.size () == 1 ? (unsigned char) k [0] : 0;
			Fl::e_state = st;
			Fl::e_text = (char *) "";
			Fl::e_length = 0;
			Fl::handle (FL_KEYBOARD, W);
			Fl::e_state = 0;
		}
		else if (c == "maplink" || c == "maplink2") {
			MapEditor *m = dynamic_cast<MapEditor *> (W->current ());
			char a1 [64], b1 [64]; int sd;
			if (m && sscanf (a.c_str (), "%63[^,],%d,%63s", a1, &sd, b1) == 3) m->test_link (a1, sd, b1, c == "maplink2");
		}
		else if (c == "maprename") {
			MapEditor *m = dynamic_cast<MapEditor *> (W->current ());
			size_t q = a.find (',');
			if (m && q != std::string::npos) m->do_rename (m->find (a.substr (0, q)), a.substr (q + 1).c_str ());
		}
		else if (c == "mapbackdrop") { MapEditor *m = dynamic_cast<MapEditor *> (W->current ()); char a1 [64], b1 [64]; if (m && sscanf (a.c_str (), "%63[^,],%63s", a1, b1) == 2) m->do_backdrop (m->find (a1), b1); }
		else if (c == "mapmove") { MapEditor *m = dynamic_cast<MapEditor *> (W->current ()); char nm [64]; int gx, gy; if (m && sscanf (a.c_str (), "%63[^,],%d,%d", nm, &gx, &gy) == 3) m->test_move (nm, gx, gy); }
		else if (c == "mapoptimise") { MapEditor *m = dynamic_cast<MapEditor *> (W->current ()); if (m) { int n = m->do_optimise_all (); printf ("optimised %d drawings, %d bytes\n", n, m->last_optimised); fflush (stdout); } }
		else if (c == "roomline") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); int i; char t [200]; if (r && sscanf (a.c_str (), "%d,%199[^\n]", &i, t) == 2) { printf ("roomline %d: %s\n", i, r->apply_line (i, t) ? "ok" : "refused"); fflush (stdout); } }
		else if (c == "roomoptimise") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) r->optimise (); }
		else if (c == "mapdelete") { MapEditor *m = dynamic_cast<MapEditor *> (W->current ()); bool all = a.size () > 4 && a.compare (a.size () - 4, 4, ",all") == 0; if (m) m->do_delete (m->find (all ? a.substr (0, a.size () - 4) : a), all); }
		else if (c == "roomrect") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); int a1, b1, c1, d1; if (r && sscanf (a.c_str (), "%d,%d,%d,%d", &a1, &b1, &c1, &d1) == 4) r->test_rect (a1, b1, c1, d1); }
		else if (c == "roombad") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) r->test_baddie (a); }
		else if (c == "roomraisemax") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) r->test_raise (atoi (a.c_str ())); }
		else if (c == "roombsel") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) { r->set_layer (1); r->bselect (atoi (a.c_str ())); } }
		else if (c == "roomlayer") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) r->set_layer (atoi (a.c_str ())); }
		else if (c == "roomsel") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) { r->set_tool (0); r->select (atoi (a.c_str ())); } }
		else if (c == "roomtool") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); int t1, t2, w1 = 1, h1 = 1; if (r && sscanf (a.c_str (), "%d,%d,%d,%d", &t1, &t2, &w1, &h1) >= 2) { r->tile = t2; r->pw = w1; r->ph = h1; r->set_tool (t1); } }
		else if (c == "roomblock") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); int a1, b1, c1, d1 = 0, e1 = 0; if (r && sscanf (a.c_str (), "%d,%d,%d,%d,%d", &a1, &b1, &c1, &d1, &e1) >= 3) r->test_block (a1, b1, c1, d1, e1); }
		else if (c == "roompiece") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); char n [100]; int a1, b1; if (r && sscanf (a.c_str (), "%99[^,],%d,%d", n, &a1, &b1) == 3) { r->piece = n; r->set_tool (6); r->put_piece (a1, b1); } }
		else if (c == "roomsavepiece") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) { printf ("roomsavepiece %s: %s\n", a.c_str (), r->save_piece_as (a) ? "ok" : "refused"); fflush (stdout); } }
		else if (c == "roomsolid") { RoomEditor *r = dynamic_cast<RoomEditor *> (W->current ()); if (r) { r->solid = true; r->redraw (); } }
		else if (c == "mapadd") { MapEditor *m = dynamic_cast<MapEditor *> (W->current ()); if (m) m->test_add (); }
		else if (c == "resize") { int w = 0, h = 0; sscanf (a.c_str (), "%dx%d", &w, &h); W->resize (W->x (), W->y (), w, h); }
		else if (c == "cfgset") {
			ConfigEditor *e = dynamic_cast<ConfigEditor *> (W->current ());
			size_t q = a.find ('=');
			if (e && q != std::string::npos) e->test_set (a.substr (0, q), a.substr (q + 1));
		}
		else if (c == "mkeys") { MusicEditor *m = dynamic_cast<MusicEditor *> (W->current ()); if (m) m->test_keys (a); }
		else if (c == "sfxsel") { SfxEditor *f = dynamic_cast<SfxEditor *> (W->current ()); if (f) f->select (a); }
		else if (c == "sfxstep") { SfxEditor *f = dynamic_cast<SfxEditor *> (W->current ()); if (f) f->add_step (); }
		else if (c == "sfxplay") { SfxEditor *f = dynamic_cast<SfxEditor *> (W->current ()); if (f) f->play (); }
		else if (c == "pxsel") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); if (x) x->select (atoi (a.c_str ())); }
		else if (c == "pxsize") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); int a1, b1; if (x && sscanf (a.c_str (), "%d,%d", &a1, &b1) == 2) x->set_size (a1, b1); }
		else if (c == "pxpaint") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); int a1, b1, c1; if (x && sscanf (a.c_str (), "%d,%d,%d", &a1, &b1, &c1) == 3) x->test_paint (a1, b1, c1); }
		else if (c == "pxop") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); if (x) x->op (atoi (a.c_str ())); }
		else if (c == "pxface") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); if (x) x->set_face (atoi (a.c_str ()) != 0); }
		else if (c == "pxaddrow") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); if (x) x->add_row (); }
		else if (c == "pxmask") { PixelEditor *x = dynamic_cast<PixelEditor *> (W->current ()); if (x) x->toggle_mask (); }
		else if (c == "help") W->manual ();
		else if (c == "cpxsel") { CpcPixelEditor *x = dynamic_cast<CpcPixelEditor *> (W->current ()); if (x) x->select (atoi (a.c_str ())); }
		else if (c == "cpxsize") { CpcPixelEditor *x = dynamic_cast<CpcPixelEditor *> (W->current ()); int a1, b1; if (x && sscanf (a.c_str (), "%d,%d", &a1, &b1) == 2) x->set_size (a1, b1); }
		else if (c == "cpxpaint") { CpcPixelEditor *x = dynamic_cast<CpcPixelEditor *> (W->current ()); int a1, b1, c1; if (x && sscanf (a.c_str (), "%d,%d,%d", &a1, &b1, &c1) == 3) x->test_paint (a1, b1, c1); }
		else if (c == "cpxpal") { CpcPixelEditor *x = dynamic_cast<CpcPixelEditor *> (W->current ()); int a1, b1; if (x && sscanf (a.c_str (), "%d,%d", &a1, &b1) == 2) x->test_palette (a1, b1); }
		else if (c == "quit") { exit (0); }
	}
}

void test_drive (MainWindow *w, const std::string &script) {
	W = w;
	std::istringstream in (script);
	std::string s;
	while (std::getline (in, s, ';')) if (!s.empty ()) cmds.push_back (s);
	Fl::add_timeout (0.5, step);
}
