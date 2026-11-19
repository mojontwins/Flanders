/*
 * TOTETE Studio - builder.cxx
 */
#include "builder.h"
#include "settings.h"
#include "files.h"
#include <FL/Fl.H>
#include <thread>
#include <mutex>
#include <deque>
#include <atomic>
extern "C" {
#include "totete.h"
}

struct Msg { int kind; std::string text; bool done; BuildResult res; };

static std::mutex mtx;
static std::deque<Msg> queue;
static std::atomic<bool> busy (false);
static BuildLine on_line;
static BuildDone on_done;

static void flush (void *) {
	std::deque<Msg> q;
	{ std::lock_guard<std::mutex> g (mtx); q.swap (queue); }
	for (Msg &m : q) {
		if (m.done) { busy = false; if (on_done) on_done (m.res); }
		else if (on_line) on_line (m.kind, m.text);
	}
}

static void post (Msg m) {
	{ std::lock_guard<std::mutex> g (mtx); queue.push_back (std::move (m)); }
	Fl::awake (flush, 0);
}

static void log_hook (int kind, const char *msg) {
	post ({ kind, msg, false, {} });
}

bool build_busy () { return busy; }

bool build_start (const std::string &dir, int what, BuildLine line, BuildDone done) {
	if (busy) return false;
	busy = true;
	on_line = line;
	on_done = done;
	std::string z = z88dk_setup ();          /* the environment for zcc */
	std::string engine = totete_dir ().empty () ? "" : join (totete_dir (), "engine");
	std::thread ([dir, what, z, engine] () {
		BuildResult r { false, -1, "" };
		tt_log = log_hook;
		if (what == BUILD_ALL && z.empty ())
			post ({ 1, "z88dk: not found (Settings)", false, {} });
		Project *p = tt_open (dir.c_str (), 0, engine.empty () ? 0 : engine.c_str ());
		if (!p) r.error = tt_error;
		else {
			tt_bytes_left = -1;
			r.ok = what == BUILD_ALL ? tt_build (p) : tt_conv (p);
			if (!r.ok) r.error = tt_error;
			r.bytes_left = tt_bytes_left;
			tt_close (p);
		}
		post ({ 0, "", true, r });
	}).detach ();
	return true;
}
