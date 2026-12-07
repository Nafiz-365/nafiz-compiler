# Architecture — MiniLang Compiler Web IDE

```
                        ┌─────────────────────────────────────────────┐
  browser               │  Flask (web/app.py)                         │
┌──────────────┐  POST  │   GET  /            → static/index.html     │
│ index.html   │ ─────► │   POST /api/compile → temp .mc file         │
│ style.css    │  JSON  │        └─ subprocess: ./compiler --json …   │
│ app.js       │ ◄───── │        └─ 5 s timeout, temp file deleted    │
└──────────────┘        └──────────────────┬──────────────────────────┘
                                           │ --json
                        ┌──────────────────▼──────────────────────────┐
                        │  CLI compiler (C)                            │
                        │                                              │
                        │  lexer.l ─► parser.y ─► ast.c ─► semantic.c  │
                        │  (Flex)    (Bison)      (AST)    (scopes +   │
                        │                                   types)    │
                        │                          │                  │
                        │                          ▼                  │
                        │                       tac.c  (TAC)          │
                        │                                              │
                        │  common.c: structured {phase,line,message}   │
                        │            error list + JSON serialiser     │
                        └─────────────────────────────────────────────┘
```

## 1. Compiler phases (the 6 mandatory modules)

| # | Module | Input → Output |
|---|--------|----------------|
| 1 | `src/lexer/lexer.l` (Flex) | characters → tokens; **lexical** errors |
| 2 | `src/parser/parser.y` (Bison) | tokens → AST; **syntax** errors |
| 3 | `src/ast/ast.{h,c}` | node constructors + indented printer |
| 4 | `src/symbol_table/symbol_table.{h,c}` | nested scope stack (`enter_scope`/`exit_scope`), `name, type, scope, line_declared` |
| 5 | `src/semantic/semantic.{h,c}` | AST + scopes → type/scope checks; **semantic** errors; records the symbol table |
| 6 | `src/codegen/tac.{h,c}` | validated AST → TAC (`tN`, `Lx`, `ifFalse`, `goto`, `print`) |

`src/common/common.{h,c}` is shared infrastructure (not a language phase):
structured error collection, string buffer, string list, JSON escaping.

`src/main.c` is the driver: it runs the phases in order and selects the
output mode.

## 2. Output modes

| Mode | Command | Content |
|------|---------|---------|
| human (default) | `./compiler file.mc` | `== AST ==`, `== TAC ==` sections + line-numbered error messages + failure summary |
| JSON | `./compiler --json file.mc` | **one** JSON document on stdout, nothing else |

```jsonc
{
  "success": true,
  "errors": [ { "phase": "lexical|syntax|semantic", "line": 4, "message": "..." } ],
  "ast": "Program\n  VarDecl int x (line 1)\n    IntLit 5\n",
  "symbol_table": [ { "name": "x", "type": "int", "scope": 0, "line_declared": 1 } ],
  "tac": [ "x = 5", "print x" ]
}
```

* `errors` empty ⇔ `success: true`.
* `tac` is `[]` whenever `success` is false (TAC only on 0 errors).
* `ast` may be non-empty on semantic/lexical errors (the parse succeeded);
  it is `""` on syntax errors.
* Exit codes: `0` ok · `1` compile errors · `2` usage/IO.

## 3. Error flow

Every phase calls `error_report(phase, line, fmt, …)`:

* **human mode** → prints `Lexical|Syntax|Semantic error at line N: …`
  immediately (classic CLI behaviour);
* **JSON mode** → only records the entry; `main.c` serialises the list.

The driver's gate logic:

```
parse
 └─ syntax errors?  → report, stop          (no AST, no semantics, no TAC)
print AST
semantic analysis
 └─ lexical/semantic errors? → report, stop (AST shown, no TAC)
generate TAC
```

## 4. Backend (`web/app.py`)

* `GET /` — serves `web/static/index.html`.
* `POST /api/compile` — body `{"code": "..."}`:
  1. validates the payload (must be a string, ≤ 100 KB);
  2. writes the code to a **safe temp `.mc` file** (`tempfile`, random name);
  3. runs `[COMPILER_PATH, "--json", tmp]` with a **5-second timeout**;
  4. **always** deletes the temp file (`finally`);
  5. returns the compiler's JSON document verbatim.
* Server-side failures (timeout, missing binary, bad JSON) use the **same
  envelope** with `"phase": "server"` so the UI renders them uniformly.

## 5. Frontend (`web/static/`)

Vanilla HTML/CSS/JS, no build step and no framework:

* **Left pane** — textarea editor with a synced line-number gutter,
  `Tab` inserts spaces, `Ctrl/Cmd+Enter` compiles, preset-example dropdown.
* **Right pane** — four tabs: **TAC Output** (coloured), **AST**
  (pre-formatted), **Symbol Table** (HTML table with type tags), **Errors**
  (line chip + phase chip + message).
* On success the UI switches to TAC; on failure it switches to Errors and
  shows a per-phase count in the status pill.

## 6. Deployment

`Dockerfile` is a two-stage build:

1. **builder** `ubuntu:24.04` + `flex bison gcc make` → `RUN make` → `./compiler`;
2. **runtime** `python:3.11-slim` + `pip install -r requirements.txt`,
   copies the binary and `web/`, then runs
   `gunicorn --bind 0.0.0.0:$PORT web.app:app`.
