# TOTETE Studio. FLTK 1.4, linked statically:
#   cmake -S . -B build -DFLTK_DIR=<fltk install>/share/fltk   (or lib/cmake/fltk)
#   cmake --build build
cmake_minimum_required (VERSION 3.15)
project (totete_studio C CXX)
set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_C_STANDARD 99)

find_package (FLTK 1.4 REQUIRED CONFIG)

# the totete tools, as a library
set (TOOLS ${CMAKE_CURRENT_SOURCE_DIR}/../totete)
add_library (totete STATIC
	${TOOLS}/art.c ${TOOLS}/lib.c ${TOOLS}/util.c ${TOOLS}/conv.c ${TOOLS}/scc.c ${TOOLS}/stc.c ${TOOLS}/mktap.c
	${TOOLS}/sfx.c ${TOOLS}/configdef.c ${TOOLS}/vendor/beeptune/song.c
	${TOOLS}/roomzx0.c ${TOOLS}/wyz.c ${TOOLS}/cpc.c ${TOOLS}/vendor/zx0/optimize.c ${TOOLS}/vendor/zx0/compress.c ${TOOLS}/vendor/zx0/memory.c)
target_include_directories (totete PUBLIC ${TOOLS})
if (NOT MSVC)
	target_compile_options (totete PRIVATE -O2 -w)
endif ()

# the languages, built in (lang/*.txt; a file next to the program wins)
set (LANG_H ${CMAKE_CURRENT_BINARY_DIR}/lang_builtin.h)
file (GLOB LANG_FILES ${CMAKE_CURRENT_SOURCE_DIR}/lang/*.txt)
add_custom_command (OUTPUT ${LANG_H}
	COMMAND ${CMAKE_COMMAND} -DOUT=${LANG_H} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/lang -P ${CMAKE_CURRENT_SOURCE_DIR}/embed_lang.cmake
	DEPENDS ${LANG_FILES} ${CMAKE_CURRENT_SOURCE_DIR}/embed_lang.cmake)

if (WIN32)
	set (STUDIO_RC res/studio.rc)
endif ()
add_executable (totete-studio WIN32 ${STUDIO_RC}
	src/main.cxx src/i18n.cxx src/theme.cxx src/settings.cxx src/files.cxx
	src/mainwin.cxx src/projtree.cxx src/editors.cxx src/builder.cxx src/newproject.cxx src/testdrive.cxx
	src/highlight.cxx src/symbols.cxx src/codeeditor.cxx src/configform.cxx
	src/rooms.cxx src/roomopt.cxx src/mapfile.cxx src/mapeditor.cxx src/roomeditor.cxx
	src/sfxeditor.cxx src/storyeditor.cxx src/scriptpreview.cxx src/musiceditor.cxx src/pixels.cxx src/tileprops.cxx src/pixeleditor.cxx src/cpcpixeleditor.cxx src/wyzeditor.cxx src/helpwin.cxx src/vendor/audio.c
	${LANG_H})
target_include_directories (totete-studio PRIVATE ${CMAKE_CURRENT_BINARY_DIR} src)
target_link_libraries (totete-studio PRIVATE totete fltk::images fltk::fltk)
if (WIN32)
	target_link_libraries (totete-studio PRIVATE winmm -static)
else ()
	# FLTK with a static libXft: its own dependencies (shared, on every desktop)
	target_link_libraries (totete-studio PRIVATE fontconfig freetype Xrender X11 pthread)
	set (CMAKE_CXX_STANDARD_LIBRARIES "${CMAKE_CXX_STANDARD_LIBRARIES} -lfreetype -lfontconfig")
endif ()

# flanders: the same program, named Flanders Studio (BRAND_FLANDERS)
add_executable (flanders WIN32 ${STUDIO_RC}
	src/main.cxx src/i18n.cxx src/theme.cxx src/settings.cxx src/files.cxx
	src/mainwin.cxx src/projtree.cxx src/editors.cxx src/builder.cxx src/newproject.cxx src/testdrive.cxx
	src/highlight.cxx src/symbols.cxx src/codeeditor.cxx src/configform.cxx
	src/rooms.cxx src/roomopt.cxx src/mapfile.cxx src/mapeditor.cxx src/roomeditor.cxx
	src/sfxeditor.cxx src/storyeditor.cxx src/scriptpreview.cxx src/musiceditor.cxx src/pixels.cxx src/tileprops.cxx src/pixeleditor.cxx src/cpcpixeleditor.cxx src/wyzeditor.cxx src/helpwin.cxx src/vendor/audio.c
	${LANG_H})
target_include_directories (flanders PRIVATE ${CMAKE_CURRENT_BINARY_DIR} src)
target_link_libraries (flanders PRIVATE totete fltk::images fltk::fltk)
if (WIN32)
	target_link_libraries (flanders PRIVATE winmm -static)
else ()
	# FLTK with a static libXft: its own dependencies (shared, on every desktop)
	target_link_libraries (flanders PRIVATE fontconfig freetype Xrender X11 pthread)
	set (CMAKE_CXX_STANDARD_LIBRARIES "${CMAKE_CXX_STANDARD_LIBRARIES} -lfreetype -lfontconfig")
endif ()
target_compile_definitions (flanders PRIVATE BRAND_FLANDERS)

