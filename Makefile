# ------------------------------------------------------------------
# Makefile - Nafiz-365 Compiler & Bytecode VM
#
#   make            build ./compiler (objects placed in build/)
#   make test       build + run the .nkt test suite (Node.js)
#   make web        run the Next.js website & Playground dev server
#   make clean      remove build/ directory and compiler binary
# ------------------------------------------------------------------

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=gnu99 -Isrc -I.
LDFLAGS =

ifeq ($(OS),Windows_NT)
EXEEXT  = .exe
MKDIR_P = if not exist "$(subst /,\,$(1))" mkdir "$(subst /,\,$(1))"
RM_RF   = if exist "$(subst /,\,$(1))" rmdir /S /Q "$(subst /,\,$(1))"
RM_F    = if exist "$(subst /,\,$(1))" del /Q "$(subst /,\,$(1))"
else
EXEEXT  =
MKDIR_P = mkdir -p "$(1)"
RM_RF   = rm -rf "$(1)"
RM_F    = rm -f "$(1)"
endif

TARGET   = compiler$(EXEEXT)
BUILD    = build

SRCS = src/main.c \
       src/common.c \
       src/lexer/lexer.c \
       src/ast/ast.c \
       src/parser/parser.c \
       src/symbol_table/symbol_table.c \
       src/semantic/semantic.c \
       src/codegen/bytecode.c \
       src/vm/vm.c

OBJS = $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(BUILD)/%.o: src/%.c
	@$(call MKDIR_P,$(dir $@))
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/main.o: src/main.c src/common.h src/lexer/lexer.h src/ast/ast.h \
                 src/parser/parser.h src/semantic/semantic.h \
                 src/codegen/bytecode.h src/vm/vm.h
$(BUILD)/common.o: src/common.c src/common.h
$(BUILD)/lexer/lexer.o: src/lexer/lexer.c src/lexer/lexer.h src/common.h
$(BUILD)/ast/ast.o: src/ast/ast.c src/ast/ast.h src/common.h
$(BUILD)/parser/parser.o: src/parser/parser.c src/parser/parser.h \
                          src/ast/ast.h src/lexer/lexer.h src/common.h
$(BUILD)/symbol_table/symbol_table.o: src/symbol_table/symbol_table.c \
                                      src/symbol_table/symbol_table.h \
                                      src/ast/ast.h src/common.h
$(BUILD)/semantic/semantic.o: src/semantic/semantic.c src/semantic/semantic.h \
                              src/symbol_table/symbol_table.h src/ast/ast.h src/common.h
$(BUILD)/codegen/bytecode.o: src/codegen/bytecode.c src/codegen/bytecode.h \
                             src/ast/ast.h src/common.h
$(BUILD)/vm/vm.o: src/vm/vm.c src/vm/vm.h src/codegen/bytecode.h src/common.h

test: $(TARGET)
	node tests/run_tests.js "$(CURDIR)/$(TARGET)"

web: $(TARGET)
	cd web && npm run dev

clean:
	@$(call RM_RF,$(BUILD))
	@$(call RM_F,$(TARGET))

.PHONY: all test web clean
