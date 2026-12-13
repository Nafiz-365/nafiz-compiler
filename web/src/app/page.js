import Link from "next/link";
import Footer from "@/components/Footer";

const HERO_SNIPPET = `int x;
int y;
bool flag;

x = 10;
y = 0;
flag = true;

while (x > 0) {
    y = y + x;
    x = x - 1;
}

if (flag == true) {
    print y;
} else {
    print x;
}`;

export default function HomePage() {
    return (
        <main>
            <section className="hero">
                <div className="container hero-grid">
                    <div>
                        <span className="hero-eyebrow">Compiler Construction Lab Project</span>
                        <h1>Mini <span style={{ color: "var(--cyan)" }}>Language Compiler</span></h1>
                        <p className="hero-sub">
                            A C implementation of lexical analysis, syntax analysis,
                            AST construction, semantic checking, nested scopes,
                            and Three Address Code generation.
                        </p>
                        <div className="hero-actions">
                            <Link href="/playground" className="btn-primary">Open Playground</Link>
                            <Link href="/docs" className="btn-secondary">Read Documentation</Link>
                        </div>
                        <div className="cli-snippet">make &amp;&amp; ./compiler examples/manual.nkt</div>
                    </div>
                    <div className="code-card">
                        <div className="code-card-head"><span>manual.nkt</span><span>Mini Language</span></div>
                        <pre>{HERO_SNIPPET}</pre>
                    </div>
                </div>
            </section>
            <section className="section">
                <div className="container">
                    <h2 className="section-title">Required Features</h2>
                    <div className="feature-grid">
                        <div className="feature-card"><h3>Lexical Analyzer</h3><p>Recognizes keywords, identifiers, literals, operators, braces, and semicolons.</p></div>
                        <div className="feature-card"><h3>Syntax Analyzer</h3><p>Bison CFG parser with line-numbered syntax errors and recovery.</p></div>
                        <div className="feature-card"><h3>AST</h3><p>Readable tree representation shared by semantic analysis and code generation.</p></div>
                        <div className="feature-card"><h3>Symbol Table</h3><p>Nested scopes with redeclaration, undeclared-name, and scope checks.</p></div>
                        <div className="feature-card"><h3>Semantic Analysis</h3><p>Checks types, assignments, conditions, and logical or numeric operators.</p></div>
                        <div className="feature-card"><h3>Three Address Code</h3><p>Arithmetic, relational, print, control-flow labels, and conditional jumps.</p></div>
                    </div>
                </div>
            </section>
            <section className="section">
                <div className="container">
                    <h2 className="section-title">Compiler Pipeline</h2>
                    <div className="pipeline-row">
                        <div className="pipe-step"><div className="pipe-num">01</div><h4>Lexer</h4><p>Source to tokens</p></div>
                        <div className="pipe-step"><div className="pipe-num">02</div><h4>Parser</h4><p>Tokens to AST</p></div>
                        <div className="pipe-step"><div className="pipe-num">03</div><h4>Semantic</h4><p>Types and scopes</p></div>
                        <div className="pipe-step"><div className="pipe-num">04</div><h4>Codegen</h4><p>AST to TAC</p></div>
                        <div className="pipe-step"><div className="pipe-num">05</div><h4>Playground</h4><p>Live inspection</p></div>
                    </div>
                </div>
            </section>
            <Footer />
        </main>
    );
}
