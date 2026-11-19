/*
 * TOTETE Studio - newproject.h
 * New project: a folder with a copy of the engine and of a starting game.
 */
#pragma once
#include <string>

/* the dialog, then the copying; the new folder, or "" */
std::string new_project_dialog ();

/* the copying alone: TOTETE's examples/STARTER and engine/ into dir */
bool create_project (const std::string &dir, const std::string &starter, std::string &err);
