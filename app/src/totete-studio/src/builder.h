/*
 * TOTETE Studio - builder.h
 * Builds a game in a thread (the totete library + zcc), so the window
 * stays alive; its messages come back to the main thread as they happen.
 */
#pragma once
#include <string>
#include <functional>

enum { BUILD_ALL, BUILD_CONV };

struct BuildResult {
	bool ok;
	long bytes_left;                    // after compiling; -1 if it didn't get there
	std::string error;
};

/* kind: 0 info, 1 warning, 2 error (util.h's TT_*) */
using BuildLine = std::function<void (int kind, const std::string &text)>;
using BuildDone = std::function<void (const BuildResult &)>;

bool build_busy ();
bool build_start (const std::string &project_dir, int what, BuildLine line, BuildDone done);
