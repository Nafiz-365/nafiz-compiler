# MiniLang — Language Specification

A tiny, statically-typed, block-structured language. This is the **fixed**
specification: the compiler implements exactly these features and nothing
else.

---

## 1. Lexical structure

### Comments (discarded by the lexer)

| Form      | Example                |
|-----------|------------------------|
| Line      | `// to end of line`    |
| Block     | `/* may span lines */` |

Comments produce **no tokens** and are stripped before parsing.

### Identifiers

```
[a-zA-Z_][a-zA-Z0-9_]*
```

Keywords (matched before identifiers):  
`int` `float` `bool` `if` `else` `while` `print` `true` `false`

### Literals

| Kind    | Syntax          | Example   |
|---------|-----------------|-----------|
| integer | `[0-9]+`        | `42`      |
| float   | `[0-9]+\.[0-9]+`| `3.14`    |
| boolean | `true` / `false`| `true`    |

A dot **must** have digits on both sides: `.5` and `5.` are **lexical
errors** (invalid character `.`).

### Operators

| Class      | Operators                          |
|------------|------------------------------------|
| Arithmetic | `+` `-` `*` `/` `%`  (binary), `-` (unary) |
| Relational | `<` `>` `<=` `>=` `==` `!=`        |
| Logical    | `&&` `\|\|` `!`                    |
| Assignment | `=`                                |

### Delimiters

`{` `}` `(` `)` `;`

---

## 2. Types

`int`, `float`, `bool` — statically checked, **no implicit conversions**.

---

## 3. Grammar (informal EBNF)

```
program     ::= { stmt }
stmt        ::= decl | assign | if_stmt | while_stmt | print_stmt | block
decl        ::= type IDENT [ "=" expr ] ";"
type        ::= "int" | "float" | "bool"
assign      ::= IDENT "=" expr ";"
if_stmt     ::= "if" "(" expr ")" stmt [ "else" stmt ]
while_stmt  ::= "while" "(" expr ")" stmt
print_stmt  ::= "print" expr ";"
block       ::= "{" { stmt } "}"

expr        ::= logic
logic       ::= rel { ("&&" | "||") rel }          // left-assoc
rel         ::= add { ("<"|">"|"<="|">="|"=="|"!=") add }
add         ::= mul { ("+"|"-") mul }              // left-assoc
mul         ::= unary { ("*"|"/"|"%") unary }      // left-assoc
unary       ::= ("-"|"!") unary | primary
primary     ::= INT | FLOAT | "true" | "false"
              | IDENT | "(" expr ")"
```

**Dangling else:** `else` binds to the *nearest* preceding `if` (resolved
with Bison `%precedence` markers, no grammar ambiguity).

**Operator precedence** (lowest → highest):

1. `&&` `||` (left)
2. `<` `>` `<=` `>=` `==` `!=` (non-associative chains are parsed left)
3. `+` `-` (left)
4. `*` `/` `%` (left)
5. unary `-` `!` (right)

---

## 4. Scoping rules

* The whole program is **scope 0**.
* Every `{ ... }` block opens a **new scope**, including `if`/`while`
  bodies (even single statements — they are wrapped in an implicit block).
* A name is visible from its declaration to the end of its scope.
* Inner declarations **shadow** outer ones of the same name.
* Using a name that exists only in an *ended* scope is a **scope
  violation** (distinct from an undeclared name).

---

## 5. Type rules

| Construct | Rule |
|-----------|------|
| `+ - * /` | operands must be `int` or `float` (any mix); result is `float` if either side is `float`, else `int` |
| `%`       | **both operands must be `int`** — `float % ...` is an error |
| unary `-` | operand must be `int` or `float` |
| `< > <= >=` | operands must be `int` or `float`; result `bool` |
| `== !=`   | operands must have the **same** type; result `bool` |
| `&& \|\|` | **both operands must be `bool`**; result `bool` |
| `!`       | operand must be `bool`; result `bool` |
| decl init | initializer type must **exactly** match the declared type |
| assign    | value type must **exactly** match the variable's type |
| `if`/`while` condition | must be `bool` |

---

## 6. Diagnostics

All errors carry a **line number** and one of three phases:

| Phase | Examples |
|-------|----------|
| **lexical**  | invalid character `'%'`-like junk (e.g. `$`, `@`, stray `.`) |
| **syntax**   | missing `;` / `)` / `}`, empty expression, unexpected token |
| **semantic** | undeclared use, same-scope redeclaration, scope violation, type mismatch (decl/assign), `%` on floats, logical ops on numbers, arithmetic on `bool`, non-`bool` condition |

Pipeline gating:

* **syntax errors** → stop before semantic analysis and TAC.
* **lexical / semantic errors** → AST is shown, but **no TAC** is emitted.
* **0 errors** → TAC is generated.

Exit codes: `0` success · `1` compile errors · `2` usage/IO problem.

---

## 7. TAC output

Generated only for a fully valid program:

* temporaries `t1, t2, …`
* labels `L1, L2, …`
* three-way instructions: `ifFalse <addr> goto Lx`, `goto Lx`, `print <addr>`
* assignments `x = t1`, arithmetic `t1 = a + b`, labels on their own line

```
L1:
t1 = i < 5
ifFalse t1 goto L2
t2 = i + 1
i = t2
goto L1
L2:
print sum
```
