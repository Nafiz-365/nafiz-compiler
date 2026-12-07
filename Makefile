# ------------------------------------------------------------------
# Makefile - builds the NKT v2 compiler & Bytecode VM (`compiler`)
#
#   make            build the compiler + VM binary
#   make test       build + run the .nkt test suite (Node.js)
#   make web        run the Next.js Web IDE dev server
#   make clean      remove object files and binary
# ------------------------------------------------------------------

CC      = gcc
CFLAGS  = -Wall -Wextra -std=gnu99 -g -Isrc -I.
LDFLAGS =

ifeq ($(OS),Windows_NT)
EXEEXT  = .exe
else
EXEEXT  =
endif

TARGET = compiler$(EXEEXT)

OBJS = src/main.o \
       src/common.o \
       src/lexer/lexer.o \
       src/ast/ast.o \
       src/parser/parser.o \
       src/symbol_table/symbol_table.o \
       src/semantic/semantic.o \
       src/codegen/bytecode.o \
       src/vm/vm.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

src/main.o: src/main.c src/common.h src/lexer/lexer.h src/ast/ast.h \
            src/parser/parser.h src/semantic/semantic.h \
            src/codegen/bytecode.h src/vm/vm.h
	$(CC) $(CFLAGS) -c $< -o $@

src/common.o: src/common.c src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/lexer/lexer.o: src/lexer/lexer.c src/lexer/lexer.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/ast/ast.o: src/ast/ast.c src/ast/ast.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/parser/parser.o: src/parser/parser.c src/parser/parser.h \
                     src/ast/ast.h src/lexer/lexer.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/symbol_table/symbol_table.o: src/symbol_table/symbol_table.c \
                                 src/symbol_table/symbol_table.h \
                                 src/ast/ast.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/semantic/semantic.o: src/semantic/semantic.c src/semantic/semantic.h \
                         src/symbol_table/symbol_table.h src/ast/ast.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/codegen/bytecode.o: src/codegen/bytecode.c src/codegen/bytecode.h \
                        src/ast/ast.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

src/vm/vm.o: src/vm/vm.c src/vm/vm.h src/codegen/bytecode.h src/common.h
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TARGET)
	node tests/run_tests.js "$(CURDIR)/$(TARGET)"

web: $(TARGET)
	cd web && npm run dev

clean:
ifeq ($(OS),Windows_NT)
	-del /Q compiler.exe 2>NUL
	-del /Q src\*.o src\lexer\*.o src\ast\*.o src\parser\*.o src\symbol_table\*.o src\semantic\*.o src\codegen\*.o src\vm\*.o 2>NUL
else
	rm -f $(TARGET) src/*.o src/lexer/*.o src/ast/*.o src/parser/*.o src/symbol_table/*.o src/semantic/*.o src/codegen/*.o src/vm/*.o
endif

.PHONY: all test web clean
