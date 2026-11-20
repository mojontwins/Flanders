# TOTETE Studio

The application to make TOTETE games: a project tree, editors in tabs, the
build output, and Build / Run. FLTK 1.4 (static), C++17; the totete tools
are linked in as a library (`../totete/totete.h`).

Phase 5 (this): the room editor (a room in the tree), roomed's tools in
two layers. Tiles: Select / Char / Rect / Pattern / Zigzag, the tileset
in the chosen colours, W x H, ink, paper, bright (solid), flash (deadly),
the backdrop and HDR1, the object list (Up, Down, Delete, Apply); right
click takes a cell's tile and colour; G grid, K solid cells. Baddies:
the room's baddies with their figures and, by the behaviour's shape in
list.txt, handles to drag (path, span, box, fall, cells); Add, Delete,
the numbers (labelled as list.txt says); MAX_ENEMIES counted; the player's
start dragged in the start room. Ctrl+Z / Ctrl+Y.

Phase 4: the room graph (Map in the tree): the rooms of map.txt
drawn as the engine draws them, the exits as links between their sides.
Drag a side's handle onto a room for an exit that way (Shift: both
ways); drag rooms to move them; double click to edit one; right click
for start, fly, rename, duplicate (same drawing, its own exits), delete;
DEL deletes the selected room or link; wheel / + / - zoom, Home fits,
dragging the background pans; Ctrl+Z undoes. Saving writes map.txt
(rooms placed with "at X Y"), rooms.txt for new rooms, and the script:
rooms named by number become names, renamed rooms get their new name.

Phase 3: the text editor (syntax colours for C with its #asm as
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
else the program's folder (the package) or one above it (the sources);
z88dk is the setting, else `env/z88dk` in TOTETE's folder, else the
environment (ZCCCFG). The z88dk config is rewritten for wherever z88dk is
(build/zcc/zx.cfg). Settings are kept by FLTK's preferences (per user).

Phase 3 also: no tabs: the part picked in the tree fills the right side
under its title; parts stay open, hidden (the tree marks unsaved ones
with *), Ctrl+W closes one. Growing the window grows the view; the tree
and the output keep their size (drag their edges to change them). The
editors' font and size are in Settings.
