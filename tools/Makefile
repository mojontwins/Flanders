# TOTETE tools: one program, C99 and the standard library.
#   make            ./totete for this system
#   make windows    totete.exe (WINCC = a MinGW gcc)
CC ?= cc
CFLAGS ?= -O2 -Wall -Wno-unused-function
WINCC ?= x86_64-w64-mingw32-gcc
SRC = main.c util.c conv.c scc.c mktap.c

totete: $(SRC) util.h project.h
	$(CC) $(CFLAGS) -o $@ $(SRC) -lm

windows: totete.exe
totete.exe: $(SRC) util.h project.h
	$(WINCC) $(CFLAGS) -o $@ $(SRC) -lm

clean:
	rm -f totete totete.exe
