# Nafiz-365 Language & Formal Grammar (`CFG.md`)

**Nafiz-365** (`.nkt`) is a statically-typed, indentation-based programming language with `let` local type inference, functions (`fn`), structs (`struct`), dynamic arrays (`T[]`), strings (`str`), and a stack-based Bytecode VM written in C.

---

## 1. Lexical Structure

- **Layout Tokens:** `INDENT`, `DEDENT`, `NEWLINE` (4-space indentation blocks; newlines and indentation are ignored inside `(...)` and `[...]`)
- **Comments:** `# ...`, `// ...`, and `/* ... */` (discarded by lexer)
- **Identifiers:** `[a-zA-Z_][a-zA-Z0-9_]*`
- **Literals:**
    - Integer: `[0-9]+`
    - Float: `[0-9]+\.[0-9]+`
    - Boolean: `true`, `false`
    - String: `"..."` with `\n`, `\t`, `\r`, `\"`, `\\`, `\0`
- **Keywords:** `let`, `fn`, `struct`, `return`, `if`, `elif`, `else`, `while`, `for`, `in`, `break`, `continue`, `int`, `float`, `bool`, `str`, `void`, `and`, `or`, `not`
- **Operators & Delimiters:** `+`, `-`, `*`, `/`, `%`, `==`, `!=`, `<`, `>`, `<=`, `>=`, `&&`, `||`, `!`, `=`, `->`, `..`, `(`, `)`, `[`, `]`, `:`, `,`, `.`
- **Built-in Functions:** `print(...)`, `len(x)`, `push(arr, val)`, `pop(arr)`, `str(x)`, `int(x)`, `float(x)`

---

## 2. Context-Free Grammar (EBNF)

```bnf
program     ::= { stmt NEWLINE } EOF
stmt        ::= let_stmt
              | fn_decl
              | struct_decl
              | if_stmt
              | while_stmt
              | for_stmt
              | "break" NEWLINE
              | "continue" NEWLINE
              | "return" [ expr ] NEWLINE
              | lvalue "=" expr NEWLINE
              | expr NEWLINE

let_stmt    ::= "let" ID [ ":" type ] "=" expr NEWLINE
fn_decl     ::= "fn" ID "(" [ param_list ] ")" [ "->" type ] block
struct_decl ::= "struct" ID ":" NEWLINE INDENT { ID ":" type NEWLINE } DEDENT
if_stmt     ::= "if" expr block { "elif" expr block } [ "else" block ]
while_stmt  ::= "while" expr block
for_stmt    ::= "for" ID "in" expr block
block       ::= ":" NEWLINE INDENT { stmt } DEDENT

type        ::= ( "int" | "float" | "bool" | "str" | "void" | ID ) { "[" "]" }
```

### Expression Precedence (Pratt Parser, Lowest → Highest)

| Precedence | Operators                         | Notes                                      |
| ---------- | --------------------------------- | ------------------------------------------ |
| 1          | `or`, `\|\|`                      | Short-circuit logical OR                   |
| 2          | `and`, `&&`                       | Short-circuit logical AND                  |
| 3          | `==`, `!=`                        | Equality (same type)                       |
| 4          | `<`, `>`, `<=`, `>=`              | Relational (numeric)                       |
| 5          | `..`                              | Half-open integer range `[a, b)`           |
| 6          | `+`, `-`                          | Numeric add/sub; `str + str` concatenation |
| 7          | `*`, `/`, `%`                     | Multiplicative (`%` is `int` only)         |
| 8          | Unary `-`, `not`, `!`             | Prefix unary                               |
| 9          | `f(...)`, `a[i]`, `p.x`           | Calls, indexing, field access              |
| 10         | Literals, `[...]`, `ID`, `(expr)` | Primary expressions                        |
