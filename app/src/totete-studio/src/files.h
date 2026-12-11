/*
 * TOTETE Studio - files.h
 * Small helpers around files and the system.
 */
#pragma once
#include <string>
#include <vector>

std::string exe_dir ();                                 // the program's folder
bool file_exists (const std::string &path);
long long file_stamp (const std::string &path);   // changes when the file does (0: none)
bool dir_exists (const std::string &path);
bool make_dir (const std::string &path);                 // and its parents; true if it is there
bool remove_file (const std::string &path);
std::vector<std::string> list_dir (const std::string &path);   // the names in it (no folders)
bool read_file (const std::string &path, std::string &out);
bool write_file (const std::string &path, const std::string &text);
std::vector<std::string> read_lines (const std::string &path);
std::string base_name (const std::string &path);
std::string join (const std::string &a, const std::string &b);
bool copy_tree (const std::string &from, const std::string &to, const std::vector<std::string> &skip, std::string &err);
void open_with_system (const std::string &path);        // the OS's program for it
void set_env (const char *name, const std::string &value);
std::string get_env (const char *name);
std::string totete_dir ();                              // engine/ and examples/ live here
bool project_is_cpc (const std::string &dir);           // config.h says TARGET_CPC

/* a config.h line "#define NAME number": true and v = the number */
bool config_define (const std::string &line, const char *name, int &v);
