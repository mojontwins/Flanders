/*
 * TOTETE Studio - wyzeditor.cxx
 */
#include "wyzeditor.h"
#include "i18n.h"
#include "files.h"
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <cstdio>
#include <cstring>
#include <setjmp.h>
extern "C" {
#include "totete.h"
}

WyzEditor::WyzEditor (int x, int y, int w, int h, const std::string &p) : Editor (x, y, w, h), path (p) {
	l_head = new Fl_Box (x + 20, y + 20, w - 40, 26);
	l_head->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	l_head->labelfont (FL_HELVETICA_BOLD);
	l_head->labelsize (16);
	l_info = new Fl_Box (x + 20, y + 54, w - 40, 60);
	l_info->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	b_import = new Fl_Button (x + 20, y + 122, 200, 28);
	b_import->callback ([] (Fl_Widget *, void *d) {
		Fl_Native_File_Chooser fc;
		fc.title (tr ("wyz.choose"));
		fc.type (Fl_Native_File_Chooser::BROWSE_FILE);
		fc.filter ("WYZ Tracker\t*.wyz\n");
		if (fc.show () == 0 && fc.filename ()) ((WyzEditor *) d)->import_file (fc.filename ());
	}, this);
	b_remove = new Fl_Button (x + 230, y + 122, 160, 28);
	b_remove->callback ([] (Fl_Widget *, void *d) { ((WyzEditor *) d)->remove_song (); }, this);
	l_help = new Fl_Box (x + 20, y + 166, w - 40, h - 186);
	l_help->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	l_help->labelsize (12);
	resizable (l_help);
	end ();
	relabel ();
	reload ();
}

/* what the converter makes of it: errors, or the .mus's size and header */
void WyzEditor::reload () {
	if (!file_exists (path)) {
		info = tr ("wyz.none");
		b_remove->deactivate ();
	} else {
		jmp_buf jb;
		jmp_buf *old = tt_on_error;
		Buf mus = { 0, 0, 0 };
		tt_on_error = &jb;
		if (setjmp (jb)) info = trf ("wyz.bad", tt_error);
		else {
			wyz_convert (path.c_str (), &mus, 0);
			char b [300];
			snprintf (b, sizeof b, tr ("wyz.info"), mus.n, mus.n > 0 ? mus.b [0] : 0, mus.n > 1 ? mus.b [1] >> 4 : 0, (mus.n > 1 && (mus.b [1] & 1)) ? tr ("wyz.loops") : "");
			info = b;
		}
		tt_on_error = old;
		free (mus.b);
		b_remove->activate ();
	}
	l_info->label (info.c_str ());
	redraw ();
	if (on_change) on_change (this);
}

void WyzEditor::import_file (const std::string &from) {
	std::string data;
	if (!read_file (from, data)) { fl_alert ("%s", trf ("msg.cant_read", from).c_str ()); return; }
	if (!write_file (path, data)) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return; }
	reload ();
	if (g_file_changed) g_file_changed (path);
}

void WyzEditor::remove_song () {
	if (!file_exists (path)) return;
	if (fl_choice ("%s", tr ("button.cancel"), tr ("music.remove"), 0, tr ("wyz.ask_remove")) != 1) return;
	std::remove (path.c_str ());
	reload ();
}

void WyzEditor::relabel () {
	l_head->label (tr ("wyz.title"));
	b_import->label (tr ("wyz.import"));
	b_remove->label (tr ("music.remove"));
	l_help->label (tr ("wyz.help"));
	reload ();
}
