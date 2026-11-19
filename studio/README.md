# TOTETE Studio

The application to make TOTETE games: a project tree, editors in tabs, the
build output, and Build / Run. FLTK 1.4 (static), C++17; the totete tools
are linked in as a library (`../tools/totete.h`).

Phase 3 (this): the text editor (syntax colours for C with its #asm as
Z80, the script, and the data files; completion with Ctrl+Space from the
project's symbols; Go to definition with F12 or the right click; a find
and replace bar, Ctrl+F / Ctrl+H, with regular expressions, case, whole
words, in the file or the whole project; Go to line, Ctrl+G; the build's
errors marked on their lines) and the configuration form, made from the
engine's config.def (labels and help in English and Spanish), which
changes only the values in config.h.

Phase 2: the window and tree, New / Open project (a new game gets
its own copy of the engine), a plain text editor for every text file, an
image view for the PNGs, Build (in a thread; double click a `file:line`
in the output to go there) and Run (the system's program for .tap files),
Settings (language, light / dark theme, text size, z88dk's and TOTETE's
folders). English and Spanish: `lang/*.txt`, built in; a file next to the
program adds or overrides a language. The editors still to come show what
they will be and open the text they will edit.

```
./deps.sh                                   # FLTK into deps/ (see the script)
cmake -S . -B build -DFLTK_DIR=$PWD/deps/linux/share/fltk
cmake --build build                         # build/totete-studio
```

`totete-studio [GAME_DIR] [--test "cmd;cmd"]`: `--test` drives the window
for automatic checks (src/testdrive.cxx).

Where it finds things: TOTETE's folder (engine/, examples/) is the setting,
else the folder above the program's (a package: `bin/`); z88dk is the
setting, else a `z88dk/` folder in TOTETE's, else the environment
(ZCCCFG). Settings are kept by FLTK's preferences (per user).
