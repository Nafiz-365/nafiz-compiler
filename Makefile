# ------------------------------------------------------------------
# Makefile - Mini Language Compiler Front-End
#
#   make            build ./compiler (objects placed in build/)
#   make test       build + run the .nkt test suite (Node.js)
#   make web        run the Next.js website & Playground dev server
#   make clean      remove build/ directory and compiler binary
# ------------------------------------------------------------------

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=gnu99 -Isrc -I. -Ibuild/parser
LDFLAGS =

ifeq ($(OS),Windows_NT)
FLEX    = $(if $(wildcard C:/Users/*/AppData/Local/Microsoft/WinGet/Packages/WinFlexBison*/win_flex.exe),$(firstword $(wildcard C:/Users/*/AppData/Local/Microsoft/WinGet/Packages/WinFlexBison*/win_flex.exe)),win_flex)
BISON   = $(if $(wildcard C:/Users/*/AppData/Local/Microsoft/WinGet/Packages/WinFlexBison*/win_bison.exe),$(firstword $(wildcard C:/Users/*/AppData/Local/Microsoft/WinGet/Packages/WinFlexBison*/win_bison.exe)),win_bison)
else
FLEX    = flex
BISON   = bison
endif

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
       src/ast/ast.c \
       src/parser/parser_driver.c \
       src/symbol_table/symbol_table.c \
       src/semantic/semantic.c \
       src/codegen/tac.c

OBJS = $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))
OBJS += $(BUILD)/lexer/lex.yy.o $(BUILD)/parser/parser.tab.o

$(BUILD)/parser/parser.tab.c $(BUILD)/parser/parser.tab.h: src/parser/parser.y
	@$(call MKDIR_P,$(dir $(BUILD)/parser/parser.tab.c))
	$(BISON) -d -o $(BUILD)/parser/parser.tab.c src/parser/parser.y

$(BUILD)/lexer/lex.yy.c: src/lexer/lexer.l $(BUILD)/parser/parser.tab.h
	@$(call MKDIR_P,$(dir $(BUILD)/lexer/lex.yy.c))
	$(FLEX) -o $(BUILD)/lexer/lex.yy.c src/lexer/lexer.l

$(BUILD)/parser/parser.tab.o: $(BUILD)/parser/parser.tab.c
	$(CC) $(CFLAGS) -c $(BUILD)/parser/parser.tab.c -o $@

$(BUILD)/lexer/lex.yy.o: $(BUILD)/lexer/lex.yy.c $(BUILD)/parser/parser.tab.h
	$(CC) $(CFLAGS) -c $(BUILD)/lexer/lex.yy.c -o $@


all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(BUILD)/%.o: src/%.c
	@$(call MKDIR_P,$(dir $@))
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/main.o: src/main.c src/common.h src/lexer/lexer.h src/ast/ast.h \
                 src/parser/parser.h src/semantic/semantic.h \
                 src/codegen/tac.h
$(BUILD)/common.o: src/common.c src/common.h
$(BUILD)/ast/ast.o: src/ast/ast.c src/ast/ast.h src/common.h
$(BUILD)/symbol_table/symbol_table.o: src/symbol_table/symbol_table.c \
                                      src/symbol_table/symbol_table.h \
                                      src/ast/ast.h src/common.h
$(BUILD)/semantic/semantic.o: src/semantic/semantic.c src/semantic/semantic.h \
                              src/symbol_table/symbol_table.h src/ast/ast.h src/common.h
$(BUILD)/codegen/tac.o: src/codegen/tac.c src/codegen/tac.h \
                             src/ast/ast.h src/common.h

test: $(TARGET)
	node tests/run_tests.js "$(CURDIR)/$(TARGET)"

web: $(TARGET)
	cd web && npm run dev

clean:
	@$(call RM_RF,$(BUILD))
	@$(call RM_F,$(TARGET))

.PHONY: all test web clean
