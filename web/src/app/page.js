import Link from "next/link";
import Footer from "@/components/Footer";

const HERO_SNIPPET = `# Nafiz-365 (.nkt) — structs, functions, arrays & inference
struct Point:
    x: int
    y: int

fn fib(n: int) -> int:
    if n <= 1:
        return n
    return fib(n - 1) + fib(n - 2)

let origin = Point(3, 4)
let seq: int[] = []
for i in 0..7:
    push(seq, fib(i))

print("Origin:", origin)
print("Fibonacci:", seq)
`;

export default function HomePage() {
    return (
        <main>
            {/* Hero */}
            <section className="hero">
                <div className="container hero-grid">
                    <div>
                        <span className="hero-eyebrow">
                            Pure C Compiler &amp; Stack Bytecode VM
                        </span>
                        <h1>
                            Clean syntax, static types,{" "}
                            <span style={{ color: "var(--cyan)" }}>
                                Nafiz-365
                            </span>
                            .
                        </h1>
                        <p className="hero-sub">
                            An indentation-based, statically-typed programming
                            language (<code className="inline-code">.nkt</code>)
                            with local type inference, structs, recursive
                            functions, dynamic arrays, and a stack-based
                            Bytecode VM written in C.
                        </p>
                        <div className="hero-actions">
                            <Link href="/playground" className="btn-primary">
                                Open Playground
                            </Link>
                            <Link href="/docs" className="btn-secondary">
                                Read Documentation
                            </Link>
                        </div>
                        <div className="cli-snippet">
                            make &amp;&amp; ./compiler examples/sample.nkt
                        </div>
                    </div>

                    <div className="code-card">
                        <div className="code-card-head">
                            <span>sample.nkt</span>
                            <span>Nafiz-365</span>
                        </div>
                        <pre>{HERO_SNIPPET}</pre>
                    </div>
                </div>
            </section>

            {/* Features */}
            <section className="section">
                <div className="container">
                    <h2 className="section-title">Language Highlights</h2>
                    <p className="section-desc">
                        Designed for clarity from source syntax down to bytecode
                        execution.
                    </p>

                    <div className="feature-grid">
                        <div className="feature-card">
                            <h3>Indentation Syntax</h3>
                            <p>
                                Python-style 4-space blocks with{" "}
                                <code className="inline-code">INDENT</code> /{" "}
                                <code className="inline-code">DEDENT</code>{" "}
                                tokens—no noisy braces or semicolons.
                            </p>
                        </div>
                        <div className="feature-card">
                            <h3>Static Types &amp; Inference</h3>
                            <p>
                                Supports{" "}
                                <code className="inline-code">int</code>,{" "}
                                <code className="inline-code">float</code>,{" "}
                                <code className="inline-code">bool</code>,{" "}
                                <code className="inline-code">str</code>,{" "}
                                <code className="inline-code">T[]</code>, and{" "}
                                <code className="inline-code">struct</code> with{" "}
                                <code className="inline-code">let</code>{" "}
                                inference.
                            </p>
                        </div>
                        <div className="feature-card">
                            <h3>Functions &amp; Recursion</h3>
                            <p>
                                Top-level hoisting, typed parameters and return
                                values, call frames in the VM, and return-path
                                checking.
                            </p>
                        </div>
                        <div className="feature-card">
                            <h3>Structs &amp; Arrays</h3>
                            <p>
                                Construct records with{" "}
                                <code className="inline-code">Point(3, 4)</code>
                                , mutate fields and array indices, and iterate
                                with{" "}
                                <code className="inline-code">
                                    for ... in ...
                                </code>
                                .
                            </p>
                        </div>
                        <div className="feature-card">
                            <h3>Bytecode Compiler &amp; VM</h3>
                            <p>
                                Lowers validated ASTs to 34 stack opcodes with
                                disassembly, bounds checking, and step-limit
                                protection.
                            </p>
                        </div>
                        <div className="feature-card">
                            <h3>Zero External Runtimes</h3>
                            <p>
                                Written in standard C99 with a hand-crafted
                                lexer and Pratt parser—builds directly with GCC
                                and Make.
                            </p>
                        </div>
                    </div>
                </div>
            </section>

            {/* Pipeline */}
            <section className="section">
                <div className="container">
                    <h2 className="section-title">
                        Compiler &amp; VM Pipeline
                    </h2>
                    <p className="section-desc">
                        Every compilation phase is inspectable live in the{" "}
                        <Link
                            href="/playground"
                            style={{ color: "var(--cyan)" }}
                        >
                            Playground
                        </Link>{" "}
                        or via <code className="inline-code">--emit</code> /{" "}
                        <code className="inline-code">--json</code>.
                    </p>

                    <div className="pipeline-row">
                        <div className="pipe-step">
                            <div className="pipe-num">01 &middot; LEXER</div>
                            <h4>Indentation Scan</h4>
                            <p>
                                Emits tokens, INDENT/DEDENT, strings, and line
                                numbers.
                            </p>
                        </div>
                        <div className="pipe-step">
                            <div className="pipe-num">02 &middot; PARSER</div>
                            <h4>Pratt &amp; RD AST</h4>
                            <p>
                                Builds AST with precedence climbing and error
                                recovery.
                            </p>
                        </div>
                        <div className="pipe-step">
                            <div className="pipe-num">03 &middot; SEMANTIC</div>
                            <h4>Types &amp; Scopes</h4>
                            <p>
                                Two-pass hoisting, type inference, and scope
                                checks.
                            </p>
                        </div>
                        <div className="pipe-step">
                            <div className="pipe-num">04 &middot; CODEGEN</div>
                            <h4>Bytecode Emitter</h4>
                            <p>
                                Compiles AST into stack instructions and
                                constants.
                            </p>
                        </div>
                        <div className="pipe-step">
                            <div className="pipe-num">05 &middot; VM</div>
                            <h4>Stack Execution</h4>
                            <p>
                                Runs bytecode safely with call frames and heap
                                objects.
                            </p>
                        </div>
                    </div>
                </div>
            </section>

            <Footer />
        </main>
    );
}
