/*
 * TOTETE Studio - helpwin.h
 * The manual (docs/manual-LANG.html of the package) in a window of its
 * own, at a section: start, project, build, config, map, rooms, baddies,
 * script, sfx, music, pixels, code, settings, keys, cli.
 */
#pragma once
#include <string>

void show_manual (const std::string &section);
std::string manual_path ();             // the file for the language ("" if none)
