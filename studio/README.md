# TOTETE Studio

The application to make TOTETE games: a project tree, editors in tabs, the
build output, and Build / Run. FLTK 1.4 (static), C++17; the totete tools
are linked in as a library (`../tools/totete.h`).

Phase 2 (this): the window and tree, New / Open project (a new game gets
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
