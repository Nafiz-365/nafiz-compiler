# Nafiz-365 — Programming Language, Bytecode VM & Web IDE

**Nafiz-365** (`.nkt`) is a statically-typed, indentation-based programming language with a complete compiler and stack-based Bytecode VM written in **C**, paired with a **Next.js App Router** documentation site and interactive Web IDE — with **no Python** and **no Docker**.

```
source (.nkt) ─▶ lexer.c ─▶ parser.c ─▶ semantic.c ─▶ bytecode.c ─▶ vm.c
                 (INDENT/    (Pratt)     (Types +      (Bytecode)   (Run)
                  DEDENT)                 Inference)
```

---

## Project Structure

```
nafiz-compiler/
├── src/
│   ├── main.c                     CLI driver (run, --emit, --json)
│   ├── common.h / common.c        static type system, ErrorList, StrBuf, JSON helpers
│   ├── lexer/lexer.{h,c}          indentation-aware lexer (INDENT/DEDENT/NEWLINE)
│   ├── parser/parser.{h,c}        recursive-descent + Pratt expression parser
│   ├── ast/ast.{h,c}              AST nodes and indented tree printer
│   ├── symbol_table/              nested-scope symbol table
│   ├── semantic/semantic.{h,c}    two-pass type checker & `let` inference
│   ├── codegen/bytecode.{h,c}     bytecode compiler & disassembler
│   └── vm/vm.{h,c}                stack-based Bytecode VM
├── web/                           Next.js website (Home, /docs, /playground, /api/compile)
├── examples/                      sample .nkt programs
├── tests/                         regression test suite (run_tests.js)
├── docs/CFG.md                    formal language & CFG reference
├── Makefile                       build, test, web, clean targets
└── nixpacks.toml                  Docker-free Railway deployment config
```

---

## Language Highlights

- **Indentation syntax:** Clean `:` + 4-space blocks (`#`, `//`, and `/* ... */` comments)
- **Static typing + inference:** `int`, `float`, `bool`, `str`, `void`, arrays (`int[]`), `struct` records, and `let` type inference
- **Functions & Recursion:** `fn name(a: int) -> int:` with return-path verification
- **Control flow:** `if` / `elif` / `else`, `while`, `for i in 0..n`, `for item in arr`, `break`, `continue`
- **Builtins:** `print(...)`, `len(x)`, `push(arr, val)`, `pop(arr)`, `str(x)`, `int(x)`, `float(x)`

---

## Build, Test & Run

```sh
# Build compiler + Bytecode VM (`mingw32-make` on Windows)
make

# Run a Nafiz-365 program
./compiler examples/sample.nkt

# Print AST, Bytecode disassembly, and output
./compiler --emit examples/sample.nkt

# Run the regression test suite
make test
```

### Website & Interactive Playground

```sh
make
cd web
npm install
npm run dev
```

- **Website & Overview:** <http://localhost:3000>
- **Documentation:** <http://localhost:3000/docs>
- **Interactive Playground:** <http://localhost:3000/playground>

### Deployment (Railway via Nixpacks)
`nixpacks.toml` installs `gcc`, `gnumake`, and `nodejs`, builds `./compiler` and `web/`, and runs `cd web && npm start`.
