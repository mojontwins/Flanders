/*
 * TOTETE Studio - symbols.h
 * What the project defines, and where: for completion and "Go to
 * definition". Made by scanning the files (no compiler):
 *   C (.c .h of the game, its engine, build/): functions, globals,
 *     #defines, assembly labels (.name)
 *   script.txt: SUBs, ALIASes; map.txt: rooms; sound/sfx.txt: effects
 */
#pragma once
#include <string>
#include <vector>

struct Symbol {
	std::string name, file, kind;       // kind: function, variable, define, label, sub, alias, room, sfx
	int line;
};

class ProjectIndex {
	std::vector<Symbol> syms;
	std::vector<std::string> files_;
public:
	void scan (const std::string &project_dir, const std::string &engine_dir);
	void clear () { syms.clear (); files_.clear (); }
	std::vector<const Symbol *> find (const std::string &name) const;      // definitions of it
	std::vector<std::string> complete (const std::string &prefix) const;   // names, sorted, unique
	const std::vector<std::string> &files () const { return files_; }      // the text files scanned
};

ProjectIndex &project_index ();
