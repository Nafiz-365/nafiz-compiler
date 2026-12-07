# ------------------------------------------------------------------
# Makefile - builds the mini-language compiler `compiler`
#
#   make            build the compiler binary
#   make test       build + run the whole test suite
#   make web        run the browser IDE locally (Flask dev server)
#   make clean      remove generated files and objects
#
# Tools: flex, bison, gcc (any POSIX-ish environment, or MinGW on
# Windows).  Override on the command line if your tools have other
# names, e.g. on Windows with winflexbison:
#   mingw32-make FLEX=win_flex BISON=win_bison
# ------------------------------------------------------------------

CC      = gcc
CFLAGS  = -Wall -Wextra -std=gnu99 -g -Isrc -I.
LDFLAGS =

# flex/bison tool names.  On Windows, fall back to winflexbison's
# win_flex/win_bison when GNU flex/bison are not on PATH (override
# either on the command line, e.g.  mingw32-make FLEX=flex).
ifeq ($(OS),Windows_NT)
FLEX  ?= $(shell where flex  >NUL 2>&1 && echo flex  || echo win_flex)
BISON ?= $(shell where bison >NUL 2>&1 && echo bison || echo win_bison)
PYTHON ?= python
else
FLEX  ?= flex
BISON ?= bison
# Debian/Ubuntu ship `python3` only; override with PYTHON=python if yours
# is called `python`.
PYTHON ?= python3
endif

# Windows linkers produce .exe
ifeq ($(OS),Windows_NT)
EXEEXT = .exe
else
EXEEXT =
endif

TARGET = compiler$(EXEEXT)

OBJS = src/main.o \
       src/common/common.o \
       src/ast/ast.o \
       src/symbol_table/symbol_table.o \
       src/semantic/semantic.o \
       src/codegen/tac.o \
       lex.yy.o \
       parser.tab.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

# --- generated scanner / parser -----------------------------------
parser.tab.c parser.tab.h: src/parser/parser.y
	$(BISON) -d -o parser.tab.c src/parser/parser.y

lex.yy.c: src/lexer/lexer.l parser.tab.h
	$(FLEX) -o lex.yy.c src/lexer/lexer.l

# --- objects -------------------------------------------------------
parser.tab.o: parser.tab.c parser.tab.h src/ast/ast.h src/common/common.h
	$(CC) $(CFLAGS) -c parser.tab.c -o parser.tab.o

lex.yy.o: lex.yy.c parser.tab.h src/ast/ast.h src/common/common.h
	$(CC) $(CFLAGS) -c lex.yy.c -o lex.yy.o

src/main.o: src/main.c parser.tab.h src/ast/ast.h \
            src/semantic/semantic.h src/codegen/tac.h src/common/common.h
	$(CC) $(CFLAGS) -c src/main.c -o src/main.o

src/common/common.o: src/common/common.c src/common/common.h
	$(CC) $(CFLAGS) -c src/common/common.c -o src/common/common.o

src/ast/ast.o: src/ast/ast.c src/ast/ast.h src/common/common.h
	$(CC) $(CFLAGS) -c src/ast/ast.c -o src/ast/ast.o

src/symbol_table/symbol_table.o: src/symbol_table/symbol_table.c \
                                 src/symbol_table/symbol_table.h \
                                 src/ast/ast.h
	$(CC) $(CFLAGS) -c src/symbol_table/symbol_table.c -o src/symbol_table/symbol_table.o

src/semantic/semantic.o: src/semantic/semantic.c src/semantic/semantic.h \
                         src/symbol_table/symbol_table.h src/ast/ast.h \
                         src/common/common.h
	$(CC) $(CFLAGS) -c src/semantic/semantic.c -o src/semantic/semantic.o

src/codegen/tac.o: src/codegen/tac.c src/codegen/tac.h src/ast/ast.h \
                   src/common/common.h
	$(CC) $(CFLAGS) -c src/codegen/tac.c -o src/codegen/tac.o

# --- test suite ----------------------------------------------------
# Part 1: compiler tests (human output diff + --json shape checks)
# Part 2: Flask API tests (web backend, uses Flask's test client)
test: $(TARGET)
	$(PYTHON) tests/run_tests.py "$(CURDIR)/$(TARGET)"
	$(PYTHON) tests/test_api.py "$(CURDIR)/$(TARGET)"

# Part 3: frontend test (needs Node; runs app.js against a DOM shim)
test-ui:
	node tests/test_ui.js

# --- browser IDE (Flask dev server) --------------------------------
web: $(TARGET)
	$(PYTHON) web/app.py

# --- housekeeping --------------------------------------------------
clean:
ifeq ($(OS),Windows_NT)
	-del /Q compiler.exe lex.yy.c lex.yy.h lex.yy.o parser.tab.c parser.tab.h parser.tab.o parser.output 2>NUL
	-del /Q src\*.o src\common\*.o src\ast\*.o src\symbol_table\*.o src\semantic\*.o src\codegen\*.o 2>NUL
else
	rm -f $(TARGET) lex.yy.c lex.yy.o parser.tab.c parser.tab.h parser.tab.o parser.output
	rm -f src/*.o src/common/*.o src/ast/*.o src/symbol_table/*.o src/semantic/*.o src/codegen/*.o
endif

.PHONY: all test test-ui web clean
