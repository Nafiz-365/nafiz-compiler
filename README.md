# nafiz-compiler — MiniLang Compiler & Web IDE

A complete **compiler front-end for a small statically-typed language**
written in **C with Flex, Bison and GCC**, plus a **browser-based Web IDE**
(Flask backend, vanilla HTML/CSS/JS frontend) and a **Dockerfile** for cloud
deployment. The final output is **Three Address Code (TAC)** — no assembly,
no machine code.

```
source .mc ──▶ lexer.l ──▶ parser.y ──▶ AST ──▶ semantic analyzer ──▶ TAC
              (Flex)       (Bison)      (ast.c)  (semantic.c)         (tac.c)
                                       symbol_table (nested scopes)
```

Each phase only runs when the previous one succeeded: TAC is emitted
**only when there are 0 lexical, 0 syntax and 0 semantic errors**.

---

## 1. Project structure

```
nafiz-compiler/
├── src/
│   ├── main.c                     driver: file input, phases, --json output
│   ├── common/common.{h,c}        shared error list, StrBuf, JSON helpers
│   ├── lexer/lexer.l              Flex specification
│   ├── parser/parser.y            Bison grammar (CFG)
│   ├── ast/ast.{h,c}              node types, constructors, tree printer
│   ├── symbol_table/…             nested-scope symbol table
│   ├── semantic/semantic.{h,c}    scope + type checking
│   └── codegen/tac.{h,c}          Three Address Code generator
├── web/
│   ├── app.py                     Flask backend (GET /, POST /api/compile)
│   └── static/                    index.html · style.css · app.js
├── examples/                      sample valid programs (*.mc)
├── tests/                         test suite + expected outputs
│   ├── run_tests.py               human-output diff + --json shape checks
│   ├── test_api.py                Flask API tests (test client)
│   ├── test_ui.js                 frontend test (Node, DOM shim)
│   ├── make_expected.py           regenerates *.expected (maintenance)
│   ├── valid/  lexical_errors/  syntax_errors/  semantic_errors/
├── docs/
│   ├── language-spec.md           the fixed language specification
│   └── architecture.md            phase diagram, JSON schema, deployment
├── Dockerfile                     two-stage build → gunicorn
├── requirements.txt               flask, gunicorn
├── Makefile                       make / make test / make web / make clean
├── .gitignore
└── README.md
```

---

## 2. Building the CLI compiler

### Linux / macOS

```sh
# needs flex, bison, gcc, make  (e.g. apt install flex bison gcc make)
make                 # builds ./compiler
make test            # builds + runs the whole test suite
make clean
```

### Windows (MinGW + winflexbison)

1. Install **MinGW-w64** (provides `gcc` and `mingw32-make`).
2. Download **winflexbison** (portable Windows flex/bison, no admin rights):
   <https://github.com/lexxmark/winflexbison/releases> and unzip it, e.g.
   to `C:\Tools\winflexbison`.
3. Build — either add that folder to `PATH` and run plain
   `mingw32-make` (the Makefile auto-detects `flex`/`bison` then falls
   back to `win_flex`/`win_bison`), or pass the tools explicitly:

```bat
mingw32-make FLEX=C:\Tools\winflexbison\win_flex BISON=C:\Tools\winflexbison\win_bison
mingw32-make test
```

---

## 3. Using the CLI

```sh
./compiler examples/arith.mc            # human-readable output
./compiler --json examples/arith.mc     # one clean JSON document
```

**Human mode** prints section headers plus line-numbered diagnostics:

```
== AST ==
Program
  VarDecl int a (line 2)
    IntLit 10
  …
== TAC ==
t1 = b * 2
t2 = a + t1
print t2
```

```
Semantic error at line 5: undeclared variable 'y'
Compilation failed: 1 error(s) [lexical: 0, syntax: 0, semantic: 1]
```

**`--json` mode** writes *only* JSON to stdout:

```jsonc
{
  "success": false,
  "errors": [ {"phase": "semantic", "line": 5, "message": "undeclared variable 'y'"} ],
  "ast": "Program\n  …",
  "symbol_table": [ {"name": "x", "type": "int", "scope": 0, "line_declared": 3} ],
  "tac": []
}
```

* `errors` entries are `{phase, line, message}` with phase
  `lexical | syntax | semantic`.
* `ast` is the indented AST dump as a string (`""` when parsing failed).
* `symbol_table` entries are `{name, type, scope, line_declared}`.
* `tac` is an array of instruction strings — **empty whenever
  `success` is false**.

Exit codes: `0` success · `1` compile errors · `2` usage/IO problem.
All diagnostics go to **stdout**, so one stream captures a full run.

---

## 4. Running the browser IDE locally

```sh
make web                 # builds the compiler (if needed) + starts Flask
# equivalently:
python web/app.py        # http://127.0.0.1:5000   (override with PORT=…)
```

Then open **http://127.0.0.1:5000**:

> **Note:** production serving uses **gunicorn**, which is UNIX-only
> (it imports `fcntl`). On Windows, use the Flask dev server above for
> local work — gunicorn runs inside the Docker container / on Render /
> Railway (Linux), exactly as the `Dockerfile` specifies.

* **Left pane** — code editor with line numbers, a
  *Compile & Generate TAC* button (`Ctrl/Cmd+Enter` works too), and a
  dropdown of preset examples: *Valid Loop/If-Else*, *Lexical Error*,
  *Syntax Error*, *Semantic Errors*.
* **Right pane** — tabs for **TAC Output**, **AST**, **Symbol Table**
  (rendered as a table), and **Errors** (line + phase + message).

The backend endpoint:

```
POST /api/compile     body: { "code": "…" }
  → writes a safe temporary .mc file
  → runs  ./compiler --json <temp>   (5 s timeout)
  → deletes the temp file (always)
  → returns the compiler's JSON document
```

Server-side failures (timeout, missing binary) come back in the same
envelope with `"phase": "server"`.

---

## 5. Deploying with Docker

```sh
docker build -t minilang-ide .
docker run -p 8000:8000 -e PORT=8000 minilang-ide
# → http://localhost:8000
```

The `Dockerfile` is two-stage:

1. **builder** — `ubuntu:24.04` + `flex bison gcc make`, runs `make`
   to produce `./compiler`;
2. **runtime** — `python:3.11-slim`, `pip install -r requirements.txt`
   (flask + gunicorn), copies the binary and `web/`, then:

```sh
gunicorn --bind 0.0.0.0:$PORT web.app:app
```

### Render / Railway

Both platforms detect the `Dockerfile` automatically:

1. Push the repository to GitHub.
2. **Render**: *New → Web Service →* connect the repo →
   Environment = **Docker** → Deploy. Render supplies `$PORT`.
3. **Railway**: *New Project → Deploy from GitHub repo* → Railway picks
   the Dockerfile → *Settings → Port* (defaults to the `$PORT` env var).

No build commands or start commands are needed — the image's `CMD`
runs gunicorn on `$PORT`. (gunicorn is UNIX-only, so it runs in the
Linux container even when the machine that built the image is Windows.)

Optional environment variables:

| Variable | Default | Purpose |
|----------|---------|---------|
| `PORT` | `8000` | gunicorn bind port (set by the platform) |
| `COMPILER_PATH` | `/app/compiler` (in Docker) | where the binary lives |

---

## 6. Language specification (summary)

| Category   | Contents |
|------------|----------|
| Types      | `int`, `float`, `bool` (static, no implicit conversions) |
| Keywords   | `int float bool if else while print true false` |
| Identifiers| `[a-zA-Z_][a-zA-Z0-9_]*` |
| Literals   | `[0-9]+`, `[0-9]+\.[0-9]+`, `true`/`false` |
| Arithmetic | `+ - * / %`, unary `-` |
| Relational | `< > <= >= == !=` |
| Logical    | `&& \|\| !` |
| Assignment | `=` |
| Delimiters | `{ } ( ) ;` |
| Comments   | `//…` and `/*…*/`, discarded by the lexer |
| Statements | decls (`int x;` / `int x = e;`), assignment, `if`, `if-else`, `while`, `print e;`, nested `{ … }` blocks with block-level scoping |

**No other features** (no arrays, functions, `for` loops, …).

Key typing rules (full text in [`docs/language-spec.md`](docs/language-spec.md)):

* `%` requires **int** operands; `&& || !` and `if`/`while` conditions
  require **bool**; arithmetic requires numeric operands.
* Declarations and assignments need an **exact type match**
  (`bool b = 5 + 3.2;` is an error).
* Every block (including `if`/`while` bodies) opens a new scope;
  inner declarations shadow outer ones; use after the scope ended is a
  **scope violation**, distinct from an undeclared name.

---

## 7. Test suite

```sh
make test       # compiler + backend tests (Python only)
make test-ui    # frontend test (needs Node)
```

**Part 1 — compiler (`tests/run_tests.py`)**: 42 checks over the 21 `.mc`
programs, in two passes:

1. **human output** — stdout diffed against a reviewed `.expected` file,
   plus exit-code assertion (0 for `valid`, 1 for error categories);
2. **JSON output** — every program is re-run with `--json` and the reply
   must parse and match the documented shape (`success`, `errors[]`,
   `ast`, `symbol_table[]`, `tac[]`, correct exit code, no TAC on errors).

**Part 2 — backend (`tests/test_api.py`)**: 27 checks through Flask's
test client — routes, static assets, one compile per error phase, error
envelope shape, 400s for bad payloads, empty program, and temp-file
cleanup.

**Part 3 — frontend (`tests/test_ui.js`)**: 18 checks that load
`app.js` against a tiny DOM shim in Node — boot, gutter, compile flow,
TAC colouring, symbol-table table, error chips, tab switching, badge
counting and the example dropdown.

| Category (part 1) | Count | Focus |
|----------|-------|-------|
| `valid` | 5 | precedence, control flow, scoping/shadowing, logic, comments |
| `lexical_errors` | 2 | invalid characters, malformed float |
| `syntax_errors` | 4 | missing `;`, missing `)`, unbalanced `{`, empty expression |
| `semantic_errors` | 10 | undeclared, redeclaration, scope violation, type mismatch, `%` on floats, invalid assign, logical-on-numbers, non-bool `if`/`while`, arithmetic on `bool` |

After a deliberate output change:

```sh
python tests/make_expected.py   # rewrites every *.expected — then review!
```

---

## 8. Modules (viva notes)

### Lexer — `src/lexer/lexer.l`
* `%option yylineno` + `YY_USER_ACTION` copies the line into Bison's
  `yylloc`, so every AST node gets an exact line number.
* Longest-match ordering: multi-char operators before single-char
  prefixes, keywords before identifiers.
* Invalid characters → `Lexical error at line N: invalid character 'c'`
  and are **skipped**, so one bad char doesn't abort the scan.
* Comments have no action → no token produced.

### Parser — `src/parser/parser.y`
* Unambiguous CFG: all conflicts resolved by the `%left/%right/%precedence`
  table — `bison -Wall -v` reports **0 conflicts**.
* **Dangling else** via `%precedence T_THEN` / `T_ELSE`: `else` always
  binds to the *nearest* `if`.
* `%define parse.error verbose` → `unexpected X, expecting Y`;
  `yyerror` prefixes `yylineno`.
* Recovery: `stmt: error ';'` discards a broken statement up to the next
  `;` (and `block: '{' error '}'`); `yyerrok` lets several errors be
  reported in one run.

### AST — `src/ast/ast.c`
* One `Node` struct tagged with a `kind`; short constructors.
* Statement lists grow dynamically; `ast_format_tree()` builds the
  indented dump into a `StrBuf` (used by both output modes).

### Symbol table — `src/symbol_table/symbol_table.c`
* Stack of scopes, each a linked list of
  `name, type, scope, line_declared`.
* `enter_scope`/`exit_scope` open/close scopes for blocks and
  `if`/`while` bodies.
* Closed scopes stay hidden-but-searchable so the analyzer can
  distinguish **undeclared** from **out-of-scope**.

### Semantic analyzer — `src/semantic/semantic.c`
* `check_stmt` (opens scopes) + `check_expr` (returns a `Type`).
* `TYPE_ERROR` propagates silently → no error cascades.
* Records every successful declaration for the JSON `symbol_table`.

### TAC generator — `src/codegen/tac.c`
* `gen_expr` returns the *address* of a value (variable, literal or a
  fresh `tN`) and emits the code that computes it; `gen_stmt` emits
  control flow with labels `L1, L2, …`, `ifFalse … goto`, `goto`,
  `print`.
* Expressions have no side effects, so `&&`/`||` may be evaluated
  eagerly without changing meaning.
* Declarations without an initializer emit nothing.

### Driver & JSON — `src/main.c`, `src/common/common.c`
* `error_report(phase, line, fmt, …)` records every diagnostic; human
  mode prints it immediately, JSON mode serialises the list.
* `emit_json()` builds the whole document in one `StrBuf` with proper
  RFC-8259 escaping.

---

## 9. Known simplifications (by design)

* TAC uses source variable names directly; resolving shadowed variables
  to distinct storage is a back-end job (we stop at TAC).
* Error recovery is *basic* (sync on `;` / `}`), not panic-mode per token.
* `&&`/`||` are not short-circuit emitted — harmless because expressions
  cannot have side effects.
* The Flask dev server is for local use; production runs gunicorn
  (see the Dockerfile).
