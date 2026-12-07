# Nafiz-365

**Nafiz-365** (`.nkt`) is a statically-typed, indentation-based programming language with a complete compiler and stack-based Bytecode Virtual Machine written in **C99**, paired with a **Next.js App Router** documentation website and interactive browser Playground.

The entire project runs with **zero Python** and **zero Docker**—requiring only **GCC + Make** for the native compiler/VM and **Node.js** for the test suite and web platform.

```text
source (.nkt) ─▶ lexer.c ─▶ parser.c ─▶ semantic.c ─▶ bytecode.c ─▶ vm.c
                 (INDENT/    (Pratt &    (2-Pass       (34 Stack     (Stack
                  DEDENT)     RD AST)     Inference)    Opcodes)      Execution)
```

---

## Table of Contents

1. [Repository Structure](#1-repository-structure)
2. [Language Specification](#2-language-specification)
3. [Compiler & Bytecode VM Architecture](#3-compiler--bytecode-vm-architecture)
4. [CLI Usage & JSON Schema](#4-cli-usage--json-schema)
5. [Website & Interactive Playground](#5-website--interactive-playground)
6. [Building & Testing](#6-building--testing)
7. [Deployment (Railway / Nixpacks)](#7-deployment-railway--nixpacks)

---

## 1. Repository Structure

```text
nafiz-compiler/
├── src/
│   ├── main.c                        CLI driver (execute, --emit, --json)
│   ├── common.h / common.c           Type pool, ErrorList, StrBuf, StrList, JSON escaping
│   ├── lexer/lexer.{h,c}             Indentation-aware scanner (INDENT / DEDENT / NEWLINE)
│   ├── parser/parser.{h,c}           Recursive-descent statement + Pratt expression parser
│   ├── ast/ast.{h,c}                 AST node types, constructors, indented tree printer
│   ├── symbol_table/symbol_table.{h,c} Nested-scope symbol table with closed-scope retention
│   ├── semantic/semantic.{h,c}       Two-pass type checker, `let` inference, return-path check
│   ├── codegen/bytecode.{h,c}        Bytecode compiler, constant pool, disassembler
│   └── vm/vm.{h,c}                   Stack-based Bytecode VM with runtime safety guards
├── build/                            Generated .o object files (gitignored)
├── web/                              Next.js 15 App Router website & Playground IDE
│   ├── src/app/page.js               Home page (/)
│   ├── src/app/docs/page.js          Language & architecture documentation (/docs)
│   ├── src/app/playground/page.js    Interactive IDE (/playground)
│   ├── src/app/api/compile/route.js  POST /api/compile handler (executes compiler --json)
│   ├── src/components/               Shared Navbar & Footer components
│   └── src/lib/presets.js            Playground preset programs
├── examples/
│   ├── sample.nkt                    Full showcase (structs, recursion, arrays, strings)
│   ├── control_flow.nkt              if/elif/else, while, for-in, break, continue
│   └── structs_arrays.nkt            Struct records, array & field mutation
├── tests/
│   ├── run_tests.js                  Node.js regression runner (human diff + --json schema)
│   ├── valid/                        Valid program output & JSON checks
│   ├── lexical_errors/               Invalid characters & inconsistent indentation
│   ├── syntax_errors/                Missing colons / malformed syntax
│   ├── semantic_errors/              Scope violations, type mismatches, invalid break/return
│   └── runtime_errors/               Out-of-bounds indexing & runtime traps
├── docs/CFG.md                       Formal EBNF grammar & precedence reference
├── Makefile                          Build, test, web, and clean targets
├── nixpacks.toml                     Docker-free Railway deployment configuration
└── .gitignore
```

---

## 2. Language Specification

### Lexical Rules & Comments
- **Indentation Blocks:** 4-space indentation blocks opened with `:` and tracked via `TOK_INDENT` / `TOK_DEDENT` / `TOK_NEWLINE` (tabs expand to 4 spaces; newlines and indentation are ignored inside `(...)` and `[...]`).
- **Comments:** `# ...`, `// ...`, and multi-line `/* ... */` are discarded by the lexer.
- **Identifiers:** `[a-zA-Z_][a-zA-Z0-9_]*`
- **Literals:**
  - `int`: `[0-9]+` (carefully avoids consuming `0..10` range syntax as a float)
  - `float`: `[0-9]+\.[0-9]+`
  - `bool`: `true`, `false`
  - `str`: `"..."` supporting `\n`, `\t`, `\r`, `\"`, `\\`, `\0`

### Types & `let` Type Inference
Nafiz-365 is statically typed with local inference:
- Primitives: `int`, `float`, `bool`, `str`, `void`
- Arrays: `T[]` (mutable, homogeneous, e.g., `int[]`, `str[]`)
- Structs: `struct Name:` record types (instantiated positionally via `Name(arg1, arg2, ...)`)

```text
let count = 10               // inferred int
let ratio: float = 3.14      // explicit float
let active = true            // inferred bool
let nums = [1, 2, 3]         // inferred int[]
let empty: int[] = []        // annotation required for empty array []
```

### Operators & Precedence (Lowest → Highest)

| Precedence | Operators | Semantics |
|------------|-----------|-----------|
| 1 | `or`, `\|\|` | Short-circuit logical OR (`bool` only) |
| 2 | `and`, `&&` | Short-circuit logical AND (`bool` only) |
| 3 | `==`, `!=` | Structural/value equality (matching types → `bool`) |
| 4 | `<`, `>`, `<=`, `>=` | Relational comparison (numeric → `bool`) |
| 5 | `..` | Half-open integer range `[start, end)` |
| 6 | `+`, `-` | Numeric math (`int`/`float`); `str + str` concatenation |
| 7 | `*`, `/`, `%` | Multiplicative (`%` requires `int` operands) |
| 8 | Unary `-`, `not`, `!` | Prefix negation / logical NOT |
| 9 | `f(...)`, `a[i]`, `p.x` | Calls/constructors, indexing, struct field access |

### Control Flow, Functions & Structs
- **Conditionals:** `if cond:`, `elif cond:`, `else:` (conditions must be `bool`).
- **Loops:** `while cond:`, `for i in a..b:`, `for item in array_or_str:`, with `break` and `continue` statically verified to appear inside a loop.
- **Functions & Structs:** Top-level `fn` and `struct` definitions are hoisted in Pass 1 for recursion and mutual references; non-void functions are checked to ensure every control-flow path returns a matching type.

### Built-in Functions

| Builtin | Signature | Behavior |
|---------|-----------|----------|
| `print(...)` | `(any...) -> void` | Prints space-separated values followed by a newline |
| `len(x)` | `(T[] \| str) -> int` | Returns array or string length |
| `push(arr, val)` | `(T[], T) -> void` | Appends element to an array in place |
| `pop(arr)` | `(T[]) -> T` | Removes and returns the last element (traps if empty) |
| `str(x)` | `(any) -> str` | Formats any value as a string |
| `int(x)` | `(int \| float \| bool \| str) -> int` | Converts or parses an integer |
| `float(x)` | `(int \| float \| str) -> float` | Converts or parses a floating-point number |

See [docs/CFG.md](docs/CFG.md) for the formal EBNF grammar.

---

## 3. Compiler & Bytecode VM Architecture

1. **Lexer (`src/lexer/lexer.c`):** Maintains an indentation stack (`MAX_INDENT_DEPTH = 128`) and parenthesis/bracket depth counter, reporting invalid characters, unterminated strings/comments, and inconsistent indentation with line numbers.
2. **Parser (`src/parser/parser.c`):** Combines recursive descent for statements/declarations with a Pratt parser for expressions. Uses line-level panic-mode recovery (`synchronize_line`) so multiple syntax errors can be reported without crashing.
3. **AST (`src/ast/ast.c`):** Represents 24 node kinds (`NODE_PROGRAM` through `NODE_RANGE`), carries `inferred_type` annotations for codegen, and formats an indented tree dump.
4. **Symbol Table (`src/symbol_table/symbol_table.c`):** Stores variables, functions, and structs across nested scopes. Closed scopes remain linked in `all_scopes` so out-of-scope accesses produce explicit scope-violation errors (`declared at line L in scope S is not visible in scope C`).
5. **Semantic Analyzer (`src/semantic/semantic.c`):** Two-pass analysis: Pass 1 registers structs/fields and function signatures; Pass 2 resolves scopes, infers `let` types, enforces immutability on string indexing, validates loop depth for `break`/`continue`, and verifies return paths.
6. **Bytecode Compiler (`src/codegen/bytecode.c`):** Lowers the validated AST into **34 stack opcodes** (`BC_CONST`, `BC_LOAD_GLOBAL`/`LOCAL`, `BC_STORE_GLOBAL`/`LOCAL`, arithmetic/comparison ops, short-circuit jumps `BC_JMP_IF_FALSE`/`TRUE`, `BC_CALL`, `BC_CALL_BUILTIN`, `BC_MAKE_ARRAY`, `BC_INDEX_GET`/`SET`, `BC_MAKE_STRUCT`, `BC_FIELD_GET`/`SET`, `BC_RET`, `BC_HALT`) and generates disassembled output.
7. **Stack VM (`src/vm/vm.c`):** Executes bytecode with bounded resources (`STACK_MAX = 4096`, `FRAMES_MAX = 256`, `LOCALS_MAX = 4096`, `MAX_STEPS = 1000000`), tracked heap objects (`OBJ_STR`, `OBJ_ARRAY`, `OBJ_STRUCT`), division/modulo-by-zero checks, bounds checking, and captured `StrBuf` output.

---

## 4. CLI Usage & JSON Schema

```sh
# Compile and execute
./compiler examples/sample.nkt

# Print AST, Bytecode disassembly, and execution output
./compiler --emit examples/sample.nkt

# Emit structured JSON (used by the Web Playground API)
./compiler --json examples/sample.nkt
```

**Exit codes:** `0` = success, `1` = lexical/syntax/semantic/runtime error, `2` = usage or file I/O error.

**`--json` Output Format:**
```json
{
  "success": true,
  "errors": [],
  "ast": "Program\n  ...",
  "symbol_table": [
    { "name": "origin", "type": "Point", "scope": 0, "line_declared": 15 }
  ],
  "tac": [
    "0000: JMP -> 0027",
    "fn fib:",
    "..."
  ],
  "output": "Manhattan distance: 7\n..."
}
```

---

## 5. Website & Interactive Playground

The `web/` workspace is a **Next.js 15 App Router** application serving:
- **`/`** — Overview page with quickstart, language highlights, and pipeline breakdown.
- **`/docs`** — Full language and compiler architecture documentation with sticky TOC navigation.
- **`/playground`** — Split-pane `.nkt` editor with line numbers, `Tab` / `Ctrl+Enter` shortcuts, preset selector, and **Output**, **Bytecode**, **AST**, **Symbol Table**, and **Errors** tabs.
- **`POST /api/compile`** (`web/src/app/api/compile/route.js`) — Writes submitted source to a temporary `.nkt` file in `os.tmpdir()`, executes `../compiler --json <tmpFile>` (or `../compiler.exe` on Windows) with a 5-second timeout, removes the temp file in `finally`, and returns the JSON payload.

---

## 6. Building & Testing

### Build & Run Tests

```sh
# Linux / macOS
make
make test

# Windows (MinGW GCC + mingw32-make)
mingw32-make
mingw32-make test
```

`tests/run_tests.js` runs **16 automated checks** across 5 categories (`valid`, `lexical_errors`, `syntax_errors`, `semantic_errors`, `runtime_errors`) verifying both exact human-readable `.expected` output and `--json` response structure.

### Run the Web Platform Locally

```sh
make              # or mingw32-make on Windows (must build ./compiler first)
cd web
npm install
npm run dev
```

Open <http://localhost:3000> (Playground at <http://localhost:3000/playground>, Docs at <http://localhost:3000/docs>).

---

## 7. Deployment (Railway / Nixpacks)

[nixpacks.toml](nixpacks.toml) provides Docker-free Railway deployment:
- **Setup packages:** `gcc`, `gnumake`, `nodejs`
- **Build command:** `make && cd web && npm install && npm run build`
- **Start command:** `cd web && npm start`
