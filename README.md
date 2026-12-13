# Mini Programming Language Compiler

This repository implements the fixed language described in the Compiler Construction Lab Project Manual.

## Language

```text
int x;
float ratio;
bool flag;

x = 10;
ratio = 3.14;
flag = true;

while (x > 0) {
    x = x - 1;
}

if (flag == true) {
    print x;
} else {
    print ratio;
}
```

Supported types:
- `int`
- `float`
- `bool`

Supported statements:
- Variable declaration
- Assignment
- `print`
- `if` / `else`
- `while`
- Nested `{ ... }` blocks

Supported operators:
- Arithmetic: `+ - * / %`
- Relational: `< > <= >= == !=`
- Logical: `&& || !`

## Compiler Pipeline

```text
Source -> Lexer -> Parser -> AST -> Symbol Table/Semantic Analysis -> TAC
```

Lexical analysis is implemented with Flex using [lexer.l](src/lexer/lexer.l).
Bison generates the parser from [parser.y](src/parser/parser.y).

The implementation is organized into separate modules:

```text
src/
  lexer/
  parser/
  ast/
  symbol_table/
  semantic/
  codegen/
```

## Build

On Windows with MinGW:

```sh
mingw32-make
```

## Run

```sh
./compiler.exe examples/manual.nkt
./compiler.exe --emit examples/manual.nkt
./compiler.exe --json examples/manual.nkt
```

`--emit` displays the AST and TAC. `--json` produces structured output for the web playground.

## Test

```sh
mingw32-make test
```

## Team
The repository does not infer names or contributions. Before submission, replace this section with the real team member names and a short contribution summary.

## Deliverables

- Source code and Flex/Bison specifications
- Formal CFG: [docs/CFG.md](docs/CFG.md)
- Project report: [docs/PROJECT_REPORT.md](docs/PROJECT_REPORT.md)
- Presentation slides: [docs/Compiler_Construction_Project_Presentation.pptx](docs/Compiler_Construction_Project_Presentation.pptx)
- Valid and invalid test programs: [tests](tests)
- Representative example: [examples/manual.nkt](examples/manual.nkt)
