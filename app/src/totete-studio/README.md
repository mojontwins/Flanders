# TOTETE Studio

The application to make TOTETE games: a project tree, the editor of what
is picked in it filling the main area under its title, the build output,
and Build / Run. FLTK 1.4 (static), C++17; the totete tools are linked in
as a library (`../totete/totete.h`). The user's manual is
`docs/manual-en.html` / `manual-es.html` in the package (F1 opens it at
the current editor's section).

## The parts (src/)

| file | what |
|---|---|
| `mainwin` | the window: menu, toolbar, tree, the view stack (no tabs: parts stay open, hidden; `*` in the tree for unsaved ones; Ctrl+W closes), the output, Build (in a thread) and Run (the system's program for .tap files) |
| `projtree` | what the tree lists, from the game folder |
| `codeeditor`, `highlight`, `symbols` | the text editor: colours for C with `#asm` as Z80, the script and the data files; completion (Ctrl+Space), Go to definition (F12), find / replace in the file or the project, go to line, build errors on their lines |
| `configform` | config.h as a form, made from the engine's `config.def` |
| `mapeditor`, `mapfile` | the room graph of map.txt: drag exits between sides, rooms, zoom, rename / duplicate / delete (the script follows) |
| `roomeditor`, `rooms` | a room: roomed's tools (char, rect, pattern, zigzag, select) and the baddies with handles from the behaviour's shape (list.txt) |
| `roomopt` | Optimise: a drawing redone with fewer bytes, the same cells |
| `sfxeditor` | sound/sfx.txt: effects, steps, priority, the pitch graph, the exact preview (the tools' `sfx_render`) |
| `musiceditor` | sound/title.txt: Beeptune's tracker built in (`song_render` for the sound) |
| `pixeleditor`, `pixels` | tiles.png (W x H patterns as the Pattern tool lays them) and sprites.png (ink, paper, see-through in place; automatic or own mask) |
| `helpwin` | the manual in an Fl_Help_View |
| `settings`, `theme`, `i18n` | settings (FLTK preferences), light / dark, English / Spanish (`lang/*.txt`, built in; a file next to the program adds or overrides one) |
| `newproject`, `files`, `builder` | New project (a copy of an example and of the engine), files, the build |
| `vendor/audio.c` | sound out: waveOut on Windows; aplay / pw-cat / paplay on Linux |
| `testdrive` | `--test "cmd;cmd"`: drives the window for automatic checks |

## Building

```
./deps.sh                                   # FLTK into deps/ (see the script)
cmake -S . -B build -DFLTK_DIR=$PWD/deps/linux/share/fltk
cmake --build build                         # build/totete-studio
```

Windows: see the README at the top of the package (MSYS2), or cross
compile with llvm-mingw (`deps/mingw.cmake`).

`totete-studio [GAME_DIR] [--test "cmd;cmd"]`.

Where it finds things: TOTETE's folder (engine/, examples/, docs/) is the
setting, else the program's folder (the package) or one above it (the
sources); z88dk is the setting, else `env/z88dk` in TOTETE's folder, else
the environment (ZCCCFG). The z88dk config is rewritten for wherever
z88dk is (build/zcc/zx.cfg). Settings are kept by FLTK's preferences (per
user).
