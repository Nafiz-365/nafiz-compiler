# nafiz-compiler

A complete **compiler front-end for a small statically-typed language**,
written in C with **Flex**, **Bison**, **GCC** and a **Makefile**.
The final output is **Three Address Code (TAC)** — no assembly and no
machine code generation.

```
source file ──▶ lexer.l ──▶ parser.y ──▶ AST printer ──▶ semantic analyzer ──▶ TAC
               (Flex)      (Bison)        (ast.c)         (semantic.c)         (tac.c)
```

Each phase only runs when the previous one succeeded: the AST is printed
after a clean parse, and TAC is emitted **only when there are 0 lexical,
0 syntax and 0 semantic errors**.

---

## 1. Project structure

```
nafiz-compiler/
├── src/
│   ├── main.c                     driver: file input, runs all phases
│   ├── lexer/lexer.l              Flex specification
│   ├── parser/parser.y            Bison grammar (CFG)
│   ├── ast/ast.h, ast.c           node types, constructors, tree printer
│   ├── symbol_table/…             nested-scope symbol table
│   ├── semantic/semantic.h/.c     scope + type checking
│   └── codegen/tac.h, tac.c       Three Address Code generator
├── examples/                      sample valid programs (*.naf)
├── tests/                         test suite + expected outputs
│   ├── run_tests.py               runs every test and diffs the output
│   ├── make_expected.py           regenerates *.expected (maintenance)
│   ├── valid/                     must compile cleanly (exit 0)
│   ├── lexical_errors/            lexical error tests  (exit 1)
│   ├── syntax_errors/             syntax error tests   (exit 1)
│   └── semantic_errors/           all semantic error types (exit 1)
├── Makefile
├── .gitignore                     lex.yy.c, parser.tab.[ch], *.o, nafizc…
└── README.md
```

---

## 2. Building

### Linux / macOS

```sh
# needs flex, bison and gcc (e.g. apt install flex bison gcc make)
make            # builds ./nafizc
make test       # builds + runs the whole test suite
make clean
```

### Windows (MinGW + winflexbison)

1. Install **MinGW-w64** (for `gcc` and `mingw32-make`) — already required.
2. Download **winflexbison** (a portable Windows build of GNU flex/bison,
   no admin rights needed):
   <https://github.com/lexxmark/winflexbison/releases>
3. Unzip it anywhere, e.g. `C:\Tools\winflexbison`, then either
   * add that folder to `PATH`, and run
     ```bat
     mingw32-make
     mingw32-make test
     ```
     (the Makefile auto-detects `flex`/`bison` first, then falls back to
     `win_flex`/`win_bison`), **or**
   * pass the tools explicitly:
     ```bat
     mingw32-make FLEX=C:\Tools\winflexbison\win_flex BISON=C:\Tools\winflexbison\win_bison
     ```

---

## 3. Usage

```sh
./nafizc examples/arith.naf
```

Output sections:

```
== AST ==                     ← indented abstract syntax tree
Program
  VarDecl int a (line 2)
    IntLit 10
  …
== TAC ==                     ← only printed when there are no errors
a = 10
t1 = b * 2
t2 = a + t1
print t2
```

Errors are reported with line numbers and stop the pipeline:

```
Semantic error at line 8: scope violation: variable 'secret' declared at
line 5 in scope 1 is not visible in scope 0 (out of scope)
Compilation failed: 2 error(s) [lexical: 0, syntax: 0, semantic: 2]
```

Exit codes: `0` success · `1` compile errors · `2` usage/IO problem.
All diagnostics go to **stdout**, so one stream captures a full run.

---

## 4. Language specification

| Category   | Contents |
|------------|----------|
| Types      | `int`, `float`, `bool` |
| Keywords   | `int`, `float`, `bool`, `if`, `else`, `while`, `print`, `true`, `false` |
| Identifiers| `[a-zA-Z_][a-zA-Z0-9_]*` |
| Literals   | integer `[0-9]+`, float `[0-9]+\.[0-9]+`, boolean `true`/`false` |
| Arithmetic | `+` `-` `*` `/` `%` and unary `-` |
| Relational | `<` `>` `<=` `>=` `==` `!=` |
| Logical    | `&&` `\|\|` `!` |
| Assignment | `=` |
| Delimiters | `{` `}` `(` `)` `;` |
| Comments   | `//…` (line) and `/*…*/` (block), discarded by the lexer |
| Statements | declarations (`int x;` / `int x = e;`), assignments, `if`, `if-else`, `while`, `print e;`, nested `{ … }` blocks with block-level scoping |

**No other language features** (no arrays, functions, `for` loops, …).

### Typing rules

* Arithmetic (`+ - * /`) accepts `int`/`float` in any mix; if either side
  is `float` the result is `float`, otherwise `int`.
* `%` accepts **`int` operands only** (`float % float` is an error).
* Relational operators accept numeric operands and yield `bool`.
* `==`/`!=` require **both operands to have the same type**.
* `&&`, `||`, `!` require `bool` operands.
* `if`/`while` conditions must be `bool`.
* Declarations and assignments require an **exact type match**
  (no implicit conversions — `bool b = 5 + 3.2;` is an error).

---

## 5. Modules (what to say in a viva)

### Lexer — `src/lexer/lexer.l`
* `%option yylineno` keeps the current line; `YY_USER_ACTION` copies it
  into Bison's `yylloc`, so every AST node gets an exact line number.
* Multi-char operators (`<=`, `==`, `&&`, …) are matched before their
  single-char prefixes; keywords before identifiers (longest-match, then
  first-rule wins).
* Invalid characters print `Lexical error at line N: invalid character 'c'`
  and are **skipped**, so one bad character does not abort the scan.
* Comments match a rule with no action → no token is produced.

### Parser — `src/parser/parser.y`
* The CFG is unambiguous: all expression conflicts are resolved by the
  `%left/%right/%precedence` table (lowest precedence first, unary
  highest) — `bison -Wall -v` reports **0 conflicts**.
* **Dangling else** is resolved with the classic trick:
  `%precedence T_THEN` on the bare `if` rule and `%precedence T_ELSE`,
  so `else` always shifts and binds to the *nearest* `if`.
* `%define parse.error verbose` gives `unexpected X, expecting Y`
  messages; `yyerror` prefixes the line number from `yylineno`.
* Basic recovery: `stmt: error ';'` discards a broken statement up to
  the next `;` (and `block: '{' error '}'` a broken block), `yyerrok`
  re-enables reporting so several errors can be found in one run.

### AST — `src/ast/ast.c`
* One `Node` struct tagged with a `kind`; constructors are 3–8 lines.
* Statement lists grow dynamically; `ast_print_tree` is a single
  recursive walker that prints 2-space indentation per level.

### Symbol table — `src/symbol_table/symbol_table.c`
* A stack of scopes, each a linked list of symbols storing
  `name, type, scope, line_declared`.
* `enter_scope`/`exit_scope` open and close scopes for blocks and
  `if`/`while` bodies, so inner variables vanish from visibility.
* Closed scopes are kept hidden (but searchable) purely so the analyzer
  can distinguish **undeclared** from **out-of-scope** variables.

### Semantic analyzer — `src/semantic/semantic.c`
* `check_stmt` (opens scopes) + `check_expr` (returns a `Type`).
* `TYPE_ERROR` propagates silently → no error cascades.
* Reports, all line-numbered: undeclared use, scope violation,
  redeclaration in the same scope, type mismatch (decl/assignment),
  `%` on floats, logical operators on numbers, arithmetic on `bool`,
  non-`bool` conditions.

### TAC generator — `src/codegen/tac.c`
* `gen_expr` returns the *address* of a value (variable, literal or a
  fresh `tN` temporary) and emits the code that computes it;
  `gen_stmt` emits control flow with labels `L1, L2, …`,
  `ifFalse … goto`, `goto`, and `print`.
* Expressions contain no side effects, so `&&`/`||` are evaluated
  eagerly without changing program meaning.
* Declarations without an initializer emit nothing.

---

## 6. Test suite

```sh
make test                       # or: python tests/run_tests.py [binary]
```

21 tests in 4 categories, each `.naf` source paired with an
`.expected` file containing the exact stdout:

| Category           | Count | Checks |
|--------------------|-------|--------|
| `valid`            | 5     | AST + TAC, exit 0 |
| `lexical_errors`   | 2     | invalid characters, bad float literal |
| `syntax_errors`    | 4     | missing `;`, missing `)`, unbalanced `{`, empty expression |
| `semantic_errors`  | 10    | undeclared, redeclaration, scope violation, type mismatch, `%` on floats, invalid assignment, logical-on-numbers, non-bool `if`/`while` conditions, arithmetic on `bool` |

The runner compares output after normalising CRLF/LF and also asserts
the exit code (0 for `valid`, 1 for the error categories).

To update expectations after a deliberate output change:

```sh
python tests/make_expected.py   # rewrites every *.expected, then review the diff
```

---

## 7. Known simplifications (by design)

* TAC uses source variable names directly; resolving shadowed variables
  to distinct storage locations is a back-end job (we stop at TAC).
* Error recovery is *basic* (sync on `;` / `}`), not panic-mode per token.
* `&&`/`||` are not short-circuit emitted — harmless here because
  expressions cannot have side effects.
* Small allocations for tokens discarded during error recovery are
  intentionally not freed (the process exits right after reporting).
