# TOTETE tools: one program, C99 and the standard library.
#   make            ./totete for this system
#   make windows    totete.exe (WINCC = a MinGW gcc)
CC ?= cc
CFLAGS ?= -O2 -Wall -Wno-unused-function
WINCC ?= x86_64-w64-mingw32-gcc
SRC = art.c main.c lib.c util.c conv.c scc.c stc.c mktap.c sfx.c configdef.c vendor/beeptune/song.c roomzx0.c wyz.c cpc.c vendor/zx0/optimize.c vendor/zx0/compress.c vendor/zx0/memory.c

totete: $(SRC) util.h project.h totete.h
	$(CC) $(CFLAGS) -o $@ $(SRC) -lm

windows: totete.exe
totete.exe: $(SRC) util.h project.h totete.h
	$(WINCC) $(CFLAGS) -o $@ $(SRC) -lm

clean:
	rm -f totete totete.exe
