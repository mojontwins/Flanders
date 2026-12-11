/*
 * TOTETE Studio - files.cxx
 */
#include "files.h"
#include "settings.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

std::string exe_dir () {
#ifdef _WIN32
	char buf [MAX_PATH];
	DWORD n = GetModuleFileNameA (0, buf, MAX_PATH);
	return fs::path (std::string (buf, n)).parent_path ().string ();
#else
	char buf [4096];
	ssize_t n = readlink ("/proc/self/exe", buf, sizeof buf - 1);
	if (n <= 0) return ".";
	return fs::path (std::string (buf, n)).parent_path ().string ();
#endif
}

bool file_exists (const std::string &p) { std::error_code e; return fs::is_regular_file (p, e); }
long long file_stamp (const std::string &p) {
	std::error_code e;
	auto t = fs::last_write_time (p, e);
	if (e) return 0;
	auto sz = fs::file_size (p, e);
	return (long long) t.time_since_epoch ().count () * 31 + (e ? 0 : (long long) sz);
}
bool dir_exists (const std::string &p) { std::error_code e; return fs::is_directory (p, e); }
bool make_dir (const std::string &p) { std::error_code e; fs::create_directories (p, e); return fs::is_directory (p, e); }
bool remove_file (const std::string &p) { std::error_code e; return fs::remove (p, e); }
std::vector<std::string> list_dir (const std::string &p) {
	std::vector<std::string> v;
	std::error_code e;
	for (auto it = fs::directory_iterator (p, e); !e && it != fs::directory_iterator (); it.increment (e))
		if (it->is_regular_file (e)) v.push_back (it->path ().filename ().string ());
	return v;
}

bool read_file (const std::string &path, std::string &out) {
	std::ifstream f (path, std::ios::binary);
	if (!f) return false;
	std::stringstream ss;
	ss << f.rdbuf ();
	out = ss.str ();
	return true;
}

bool write_file (const std::string &path, const std::string &text) {
	std::ofstream f (path, std::ios::binary);
	if (!f) return false;
	f << text;
	return (bool) f;
}

std::vector<std::string> read_lines (const std::string &path) {
	std::vector<std::string> v;
	std::ifstream f (path, std::ios::binary);
	std::string l;
	while (std::getline (f, l)) {
		if (!l.empty () && l.back () == '\r') l.pop_back ();
		v.push_back (l);
	}
	return v;
}

std::string base_name (const std::string &p) { return fs::path (p).filename ().string (); }
std::string join (const std::string &a, const std::string &b) { return (fs::path (a) / b).string (); }

bool copy_tree (const std::string &from, const std::string &to, const std::vector<std::string> &skip, std::string &err) {
	std::error_code e;
	fs::create_directories (to, e);
	for (auto it = fs::recursive_directory_iterator (from, e); it != fs::recursive_directory_iterator (); it.increment (e)) {
		if (e) break;
		fs::path rel = fs::relative (it->path (), from, e);
		bool skipped = false;
		for (const std::string &s : skip) if (*rel.begin () == s) skipped = true;
		if (skipped) { if (it->is_directory ()) it.disable_recursion_pending (); continue; }
		fs::path dst = fs::path (to) / rel;
		if (it->is_directory ()) fs::create_directories (dst, e);
		else fs::copy_file (it->path (), dst, fs::copy_options::overwrite_existing, e);
		if (e) { err = e.message () + ": " + dst.string (); return false; }
	}
	if (e) { err = e.message (); return false; }
	return true;
}

void open_with_system (const std::string &path) {
#ifdef _WIN32
	ShellExecuteA (0, "open", path.c_str (), 0, 0, SW_SHOWNORMAL);
#elif defined (__APPLE__)
	std::string cmd = "open \"" + path + "\" &";
	if (system (cmd.c_str ())) {}
#else
	std::string cmd = "xdg-open \"" + path + "\" >/dev/null 2>&1 &";
	if (system (cmd.c_str ())) {}
#endif
}

void set_env (const char *name, const std::string &value) {
#ifdef _WIN32
	_putenv_s (name, value.c_str ());
#else
	setenv (name, value.c_str (), 1);
#endif
}

std::string get_env (const char *name) {
	const char *v = getenv (name);
	return v ? v : "";
}

/* where engine/ and examples/ are: the setting, else the program's folder
   (the package: the program is at its root) or one above it (the sources:
   app/src/totete-studio/build/) */
std::string totete_dir () {
	std::string s = settings ().totete_dir;
	if (!s.empty () && file_exists (join (s, "engine/engine.c"))) return s;
	fs::path d = exe_dir ();
	for (int i = 0; i < 6; i ++) {
		if (file_exists ((d / "engine/engine.c").string ())) return d.string ();
		d = d.parent_path ();
	}
	return "";
}

bool project_is_cpc (const std::string &dir) {
	for (const std::string &l : read_lines (join (dir, "config.h"))) {
		std::istringstream in (l);
		std::string a, b, c;
		in >> a >> b >> c;
		if (a == "#define" && b == "TARGET_CPC") return atoi (c.c_str ()) != 0;
	}
	return false;
}

bool config_define (const std::string &line, const char *name, int &v) {
	size_t i = line.find_first_not_of (" \t");
	if (i == std::string::npos || line.compare (i, 7, "#define") != 0) return false;
	std::istringstream in (line.substr (i + 7));
	std::string n, val;
	if (!(in >> n >> val) || n != name) return false;
	v = (int) strtol (val.c_str (), nullptr, 0);
	return true;
}
