# Compiler Construction Lab Project Report

## 1. Introduction

This project implements the fixed mini-language compiler defined in the Compiler Construction Lab Project Manual. The implementation is a compiler front-end that produces Three Address Code (TAC).

## 2. Objectives

The project demonstrates lexical analysis, syntax analysis, AST construction, semantic analysis, nested symbol-table scopes, and TAC generation.

## 3. Language Specification

The supported types are `int`, `float`, and `bool`. Statements include declarations, assignments, `print`, `if`/`else`, `while`, and nested blocks. The formal CFG is documented in [CFG.md](CFG.md).

## 4. Compiler Architecture

```text
Source -> Flex lexer -> Bison parser -> AST
       -> Symbol table and semantic analyzer -> TAC
```

## 5. Lexer Design

Flex rules in `src/lexer/lexer.l` recognize keywords, identifiers, integer and floating-point literals, Boolean literals, operators, delimiters, comments, and invalid characters.

## 6. Parser Design

Bison grammar in `src/parser/parser.y` recognizes declarations, assignments, print statements, if/else statements, while statements, nested blocks, and expressions. Expression precedence is defined from logical OR through unary operators.

## 7. AST

AST nodes represent declarations, assignments, print statements, control flow, blocks, literals, variable references, binary operations, and unary operations.

## 8. Semantic Analysis

The semantic analyzer reports undeclared variables, redeclarations in the same scope, scope violations, type mismatches, invalid assignments, and invalid expressions.

## 9. Symbol Table

The symbol table uses nested scopes. A declaration is visible in its current scope and child scopes, but not outside the scope where it was declared.

## 10. Intermediate Code

Expression code generation creates temporaries. Control-flow code generation emits labels and conditional or unconditional jumps. Print statements emit `print` instructions.

Example TAC:

```text
t1 = y + x
y = t1
t2 = x - 1
x = t2
ifFalse t3 goto L1
print y
```

## 11. Challenges

Common challenges include operator precedence, nested scopes, dangling else handling, Bison error recovery, and line-numbered diagnostics.

## 12. Testing

Tests cover valid programs and lexical, syntax, semantic, and redeclaration errors. Run with `mingw32-make test`.

## 13. Conclusion

The project demonstrates a complete compiler front-end for the manual's fixed language and a clear TAC output.

## 14. References

- Compiler Construction Lab Project Manual
- Flex and Bison documentation
- GCC and MinGW documentation
