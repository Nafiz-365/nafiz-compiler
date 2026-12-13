# Formal Context-Free Grammar

```ebnf
program       ::= { statement }

statement     ::= declaration
                | assignment
                | print_statement
                | if_statement
                | while_statement

declaration   ::= type identifier ";" 
                | type identifier "=" expression ";"

assignment    ::= identifier "=" expression ";"
print_statement ::= "print" ( expression | "(" expression ")" ) ";"

if_statement  ::= "if" "(" expression ")" block
                  [ "else" block ]

while_statement ::= "while" "(" expression ")" block

block         ::= "{" { statement } "}"

type          ::= "int" | "float" | "bool"

expression    ::= logical_or
logical_or    ::= logical_and { "||" logical_and }
logical_and   ::= equality { "&&" equality }
equality      ::= relational { ("==" | "!=") relational }
relational    ::= additive { ("<" | ">" | "<=" | ">=") additive }
additive      ::= multiplicative { ("+" | "-") multiplicative }
multiplicative ::= unary { ("*" | "/" | "%") unary }
unary         ::= ("!" | "-") unary | primary
primary       ::= identifier | integer | float | boolean | "(" expression ")"
```

Operator precedence from lowest to highest:

1. `||`
2. `&&`
3. `== !=`
4. `< > <= >=`
5. `+ -`
6. `* / %`
7. Unary `! -`

Comments may use `//` or `/* ... */`. Identifiers start with a letter or underscore and continue with letters, digits, or underscores.
