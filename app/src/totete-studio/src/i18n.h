/*
 * TOTETE Studio - i18n.h
 * Every visible string: tr ("key"). The texts come from lang/<code>.txt
 * (key = text, one a line, # comments), built into the program; a file
 * of that name next to the program, or in its lang/ folder, wins (to
 * add or correct a language without building). A missing key shows as
 * itself.
 */
#pragma once
#include <string>
#include <vector>

const char *tr (const char *key);
std::string trf (const char *key, const std::string &a, const std::string &b = "");  // %1 %2
void i18n_load (const std::string &code);
const std::string &i18n_code ();
std::vector<std::pair<std::string, std::string>> i18n_languages ();  // code, its name

void brand (std::string &s);          // TOTETE -> Flanders in the flanders build
