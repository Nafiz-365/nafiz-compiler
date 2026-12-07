import Link from "next/link";
import Footer from "@/components/Footer";

export const metadata = {
    title: "Documentation — Nafiz-365",
    description:
        "Official Nafiz-365 language reference: syntax, types, control flow, functions, structs, builtins, and Bytecode VM architecture.",
};

const TOC = [
    { id: "getting-started", label: "Getting Started" },
    { id: "lexical", label: "Lexical Structure" },
    { id: "types", label: "Types & Inference" },
    { id: "operators", label: "Operators & Precedence" },
    { id: "control-flow", label: "Control Flow & Loops" },
    { id: "functions-structs", label: "Functions & Structs" },
    { id: "builtins", label: "Built-in Functions" },
    { id: "architecture", label: "Compiler & Bytecode VM" },
];

export default function DocsPage() {
    return (
        <>
            <div className="docs-layout">
                <aside className="docs-sidebar">
                    <p className="docs-sidebar-title">Nafiz-365 Docs</p>
                    <nav
                        className="docs-toc"
                        aria-label="Documentation sections"
                    >
                        {TOC.map((item) => (
                            <a key={item.id} href={`#${item.id}`}>
                                {item.label}
                            </a>
                        ))}
                    </nav>
                </aside>

                <article className="docs-content">
                    <h1>Nafiz-365 Documentation</h1>
                    <p className="docs-lead">
                        Complete language reference and compiler architecture
                        guide for <strong>Nafiz-365</strong> (
                        <code className="inline-code">.nkt</code>).{" "}
                        <Link
                            href="/playground"
                            style={{ color: "var(--cyan)" }}
                        >
                            Try examples in the Playground &rarr;
                        </Link>
                    </p>

                    {/* 1. Getting Started */}
                    <section id="getting-started" className="docs-section">
                        <h2>1. Getting Started</h2>
                        <p>
                            Build the Nafiz-365 compiler and stack VM with{" "}
                            <code className="inline-code">make</code> (or{" "}
                            <code className="inline-code">mingw32-make</code> on
                            Windows), then execute any{" "}
                            <code className="inline-code">.nkt</code> source
                            file:
                        </p>
                        <pre>{`make
./compiler examples/sample.nkt          # compile & run
./compiler --emit examples/sample.nkt   # print AST, Bytecode, and output
./compiler --json examples/sample.nkt   # structured JSON output
make test                               # run regression suite`}</pre>
                    </section>

                    {/* 2. Lexical Structure */}
                    <section id="lexical" className="docs-section">
                        <h2>2. Lexical Structure</h2>
                        <p>
                            Nafiz-365 uses Python-style indentation (
                            <code className="inline-code">INDENT</code> and{" "}
                            <code className="inline-code">DEDENT</code>) to
                            delimit blocks. Tabs count as 4 spaces, and
                            newlines/indentation are ignored inside{" "}
                            <code className="inline-code">(...)</code> and{" "}
                            <code className="inline-code">[...]</code>.
                        </p>
                        <ul>
                            <li>
                                <strong>Comments:</strong>{" "}
                                <code className="inline-code"># line</code>,{" "}
                                <code className="inline-code">// line</code>,
                                and{" "}
                                <code className="inline-code">/* block */</code>
                            </li>
                            <li>
                                <strong>Identifiers:</strong>{" "}
                                <code className="inline-code">
                                    [a-zA-Z_][a-zA-Z0-9_]*
                                </code>
                            </li>
                            <li>
                                <strong>Strings:</strong> Double-quoted with
                                escapes <code className="inline-code">\n</code>,{" "}
                                <code className="inline-code">\t</code>,{" "}
                                <code className="inline-code">\r</code>,{" "}
                                <code className="inline-code">\"</code>,{" "}
                                <code className="inline-code">\\</code>,{" "}
                                <code className="inline-code">\0</code>
                            </li>
                        </ul>
                    </section>

                    {/* 3. Types & Inference */}
                    <section id="types" className="docs-section">
                        <h2>3. Types &amp; Inference</h2>
                        <p>
                            All variables are statically typed. Use{" "}
                            <code className="inline-code">let</code> to infer a
                            variable&apos;s type from its initializer, or
                            provide an explicit annotation with{" "}
                            <code className="inline-code">: type</code>{" "}
                            (required for empty arrays{" "}
                            <code className="inline-code">[]</code>).
                        </p>
                        <pre>{`let count = 10               // inferred int
let ratio: float = 3.14      // explicit float
let active = true            // inferred bool
let title = "Nafiz-365"      // inferred str
let nums = [1, 2, 3]         // inferred int[]
let empty: str[] = []        // annotation required for []`}</pre>
                        <table className="docs-table">
                            <thead>
                                <tr>
                                    <th>Type</th>
                                    <th>Description</th>
                                    <th>Example</th>
                                </tr>
                            </thead>
                            <tbody>
                                <tr>
                                    <td>
                                        <code className="inline-code">int</code>
                                    </td>
                                    <td>Signed integer</td>
                                    <td>
                                        <code className="inline-code">42</code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            float
                                        </code>
                                    </td>
                                    <td>Double-precision floating point</td>
                                    <td>
                                        <code className="inline-code">2.5</code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            bool
                                        </code>
                                    </td>
                                    <td>Boolean truth value</td>
                                    <td>
                                        <code className="inline-code">
                                            true
                                        </code>{" "}
                                        /{" "}
                                        <code className="inline-code">
                                            false
                                        </code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">str</code>
                                    </td>
                                    <td>Immutable UTF-8 string</td>
                                    <td>
                                        <code className="inline-code">
                                            &quot;hello&quot;
                                        </code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">T[]</code>
                                    </td>
                                    <td>Mutable homogeneous array</td>
                                    <td>
                                        <code className="inline-code">
                                            [10, 20]
                                        </code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            struct
                                        </code>
                                    </td>
                                    <td>User-defined record type</td>
                                    <td>
                                        <code className="inline-code">
                                            Point(3, 4)
                                        </code>
                                    </td>
                                </tr>
                            </tbody>
                        </table>
                    </section>

                    {/* 4. Operators & Precedence */}
                    <section id="operators" className="docs-section">
                        <h2>4. Operators &amp; Precedence</h2>
                        <p>
                            Expressions are parsed by a Pratt parser with
                            short-circuit evaluation for{" "}
                            <code className="inline-code">and</code> /{" "}
                            <code className="inline-code">&amp;&amp;</code> and{" "}
                            <code className="inline-code">or</code> /{" "}
                            <code className="inline-code">||</code>.
                        </p>
                        <table className="docs-table">
                            <thead>
                                <tr>
                                    <th>Precedence</th>
                                    <th>Operators</th>
                                    <th>Rules</th>
                                </tr>
                            </thead>
                            <tbody>
                                <tr>
                                    <td>1 (lowest)</td>
                                    <td>
                                        <code className="inline-code">or</code>,{" "}
                                        <code className="inline-code">||</code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            bool
                                        </code>{" "}
                                        operands, short-circuit
                                    </td>
                                </tr>
                                <tr>
                                    <td>2</td>
                                    <td>
                                        <code className="inline-code">and</code>
                                        ,{" "}
                                        <code className="inline-code">
                                            &amp;&amp;
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            bool
                                        </code>{" "}
                                        operands, short-circuit
                                    </td>
                                </tr>
                                <tr>
                                    <td>3</td>
                                    <td>
                                        <code className="inline-code">==</code>,{" "}
                                        <code className="inline-code">!=</code>
                                    </td>
                                    <td>
                                        Same type, returns{" "}
                                        <code className="inline-code">
                                            bool
                                        </code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>4</td>
                                    <td>
                                        <code className="inline-code">
                                            &lt;
                                        </code>
                                        ,{" "}
                                        <code className="inline-code">
                                            &gt;
                                        </code>
                                        ,{" "}
                                        <code className="inline-code">
                                            &lt;=
                                        </code>
                                        ,{" "}
                                        <code className="inline-code">
                                            &gt;=
                                        </code>
                                    </td>
                                    <td>
                                        Numeric operands, returns{" "}
                                        <code className="inline-code">
                                            bool
                                        </code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>5</td>
                                    <td>
                                        <code className="inline-code">..</code>
                                    </td>
                                    <td>
                                        Half-open integer range{" "}
                                        <code className="inline-code">
                                            [a, b)
                                        </code>
                                    </td>
                                </tr>
                                <tr>
                                    <td>6</td>
                                    <td>
                                        <code className="inline-code">+</code>,{" "}
                                        <code className="inline-code">-</code>
                                    </td>
                                    <td>
                                        Numeric math;{" "}
                                        <code className="inline-code">
                                            str + str
                                        </code>{" "}
                                        concatenation
                                    </td>
                                </tr>
                                <tr>
                                    <td>7</td>
                                    <td>
                                        <code className="inline-code">*</code>,{" "}
                                        <code className="inline-code">/</code>,{" "}
                                        <code className="inline-code">%</code>
                                    </td>
                                    <td>
                                        <code className="inline-code">%</code>{" "}
                                        requires{" "}
                                        <code className="inline-code">int</code>{" "}
                                        operands
                                    </td>
                                </tr>
                                <tr>
                                    <td>8 (highest)</td>
                                    <td>
                                        <code className="inline-code">-x</code>,{" "}
                                        <code className="inline-code">not</code>
                                        , <code className="inline-code">!</code>
                                    </td>
                                    <td>Prefix unary operators</td>
                                </tr>
                            </tbody>
                        </table>
                    </section>

                    {/* 5. Control Flow */}
                    <section id="control-flow" className="docs-section">
                        <h2>5. Control Flow &amp; Loops</h2>
                        <p>
                            Conditions in{" "}
                            <code className="inline-code">if</code>,{" "}
                            <code className="inline-code">elif</code>, and{" "}
                            <code className="inline-code">while</code> must
                            evaluate to{" "}
                            <code className="inline-code">bool</code>.{" "}
                            <code className="inline-code">for</code> loops
                            iterate over integer ranges (
                            <code className="inline-code">0..5</code>), arrays,
                            or strings.{" "}
                            <code className="inline-code">break</code> and{" "}
                            <code className="inline-code">continue</code> are
                            verified at compile time to appear inside a loop.
                        </p>
                        <pre>{`if score >= 90:
    print("A")
elif score >= 80:
    print("B")
else:
    print("C")

for i in 0..5:
    if i == 2:
        continue
    print(i)

for ch in "Nafiz":
    print(ch)`}</pre>
                    </section>

                    {/* 6. Functions & Structs */}
                    <section id="functions-structs" className="docs-section">
                        <h2>6. Functions &amp; Structs</h2>
                        <p>
                            Top-level{" "}
                            <code className="inline-code">struct</code> and{" "}
                            <code className="inline-code">fn</code> declarations
                            are hoisted in Pass 1, enabling mutual references
                            and recursion. Non-void functions are checked to
                            ensure every execution path returns a value.
                        </p>
                        <pre>{`struct Vec2:
    x: int
    y: int

fn dot(a: Vec2, b: Vec2) -> int:
    return a.x * b.x + a.y * b.y

let u = Vec2(2, 3)
let v = Vec2(4, 5)
u.x = 10
print(dot(u, v))`}</pre>
                    </section>

                    {/* 7. Built-ins */}
                    <section id="builtins" className="docs-section">
                        <h2>7. Built-in Functions</h2>
                        <table className="docs-table">
                            <thead>
                                <tr>
                                    <th>Function</th>
                                    <th>Signature</th>
                                    <th>Behavior</th>
                                </tr>
                            </thead>
                            <tbody>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            print(...)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (any...) -&gt; void
                                        </code>
                                    </td>
                                    <td>
                                        Prints space-separated values followed
                                        by newline
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            len(x)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (T[] | str) -&gt; int
                                        </code>
                                    </td>
                                    <td>Returns array or string length</td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            push(arr, val)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (T[], T) -&gt; void
                                        </code>
                                    </td>
                                    <td>Appends element to array in place</td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            pop(arr)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (T[]) -&gt; T
                                        </code>
                                    </td>
                                    <td>
                                        Removes and returns the last element
                                    </td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            str(x)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (any) -&gt; str
                                        </code>
                                    </td>
                                    <td>Formats any value as a string</td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            int(x)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (int|float|bool|str) -&gt; int
                                        </code>
                                    </td>
                                    <td>Converts or parses integer value</td>
                                </tr>
                                <tr>
                                    <td>
                                        <code className="inline-code">
                                            float(x)
                                        </code>
                                    </td>
                                    <td>
                                        <code className="inline-code">
                                            (int|float|str) -&gt; float
                                        </code>
                                    </td>
                                    <td>
                                        Converts or parses floating-point value
                                    </td>
                                </tr>
                            </tbody>
                        </table>
                    </section>

                    {/* 8. Architecture */}
                    <section id="architecture" className="docs-section">
                        <h2>8. Compiler &amp; Bytecode VM Architecture</h2>
                        <p>
                            The C compiler front-end and VM reside in{" "}
                            <code className="inline-code">src/</code>:
                        </p>
                        <ul>
                            <li>
                                <code className="inline-code">
                                    src/lexer/lexer.c
                                </code>{" "}
                                — Indentation-aware scanner tracking paren depth
                                and indent stack
                            </li>
                            <li>
                                <code className="inline-code">
                                    src/parser/parser.c
                                </code>{" "}
                                — Recursive-descent statement parser + Pratt
                                expression parser
                            </li>
                            <li>
                                <code className="inline-code">
                                    src/symbol_table/
                                </code>{" "}
                                — Nested-scope symbol table retaining closed
                                scopes for scope-violation diagnostics
                            </li>
                            <li>
                                <code className="inline-code">
                                    src/semantic/semantic.c
                                </code>{" "}
                                — Two-pass static type checker and{" "}
                                <code className="inline-code">let</code>{" "}
                                inference
                            </li>
                            <li>
                                <code className="inline-code">
                                    src/codegen/bytecode.c
                                </code>{" "}
                                — Emits{" "}
                                <code className="inline-code">BC_*</code> stack
                                VM instructions + disassembly
                            </li>
                            <li>
                                <code className="inline-code">src/vm/vm.c</code>{" "}
                                — Executes bytecode with call frames, heap
                                objects, division-by-zero &amp; bounds checks,
                                and step limits
                            </li>
                        </ul>
                    </section>
                </article>
            </div>
            <Footer />
        </>
    );
}
