export const PLAYGROUND_PRESETS = {
    showcase: {
        label: "Functions, Structs & Arrays",
        code: `# Nafiz-365: structs, functions, recursion, arrays, strings, type inference
struct Point:
    x: int
    y: int

fn fib(n: int) -> int:
    if n <= 1:
        return n
    return fib(n - 1) + fib(n - 2)

fn manhattan(p: Point) -> int:
    return p.x + p.y

let origin = Point(3, 4)
print("Manhattan distance:", manhattan(origin))

let fibs: int[] = []
for i in 0..8:
    if i == 7:
        continue
    push(fibs, fib(i))

print("Fibonacci:", fibs)
print("Greeting:", "Hello, " + "Nafiz-365!")
`,
    },
    control: {
        label: "Control Flow & Loops",
        code: `# if / elif / else, while, for-range, break & continue
let score = 85
if score >= 90:
    print("Grade: A")
elif score >= 80:
    print("Grade: B")
else:
    print("Grade: C")

let i = 0
while i < 6:
    i = i + 1
    if i == 2:
        continue
    if i == 5:
        break
    print("while i =", i)

for ch in "Nafiz":
    print("char:", ch)
`,
    },
    scope: {
        label: "Scope Violation",
        code: `# Semantic error: block-local variable used outside its block
let x = 10
if true:
    let secret = 42
    print("inside:", secret)
print(secret)
`,
    },
    type_mismatch: {
        label: "Type Mismatch",
        code: `# Semantic errors: type checks + break outside loop
let b: bool = 5 + 3.2
let x = 10
x = "hello"
break
`,
    },
    syntax: {
        label: "Syntax Error",
        code: `# Syntax error: missing ':' after if condition
if true
    print("oops")
`,
    },
    lexical: {
        label: "Lexical Error",
        code: `# Lexical error: invalid character
let x = 5$
print(x)
`,
    },
};
