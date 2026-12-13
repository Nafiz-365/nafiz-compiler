import Link from "next/link";
import Footer from "@/components/Footer";

export const metadata = {
    title: "Documentation — Mini Language",
    description: "Language reference and compiler architecture.",
};

export default function DocsPage() {
    return (
        <>
            <div className="docs-layout">
                <aside className="docs-sidebar">
                    <p className="docs-sidebar-title">Mini Language Docs</p>
                    <nav className="docs-toc" aria-label="Documentation sections">
                        <a href="#language">Language</a>
                        <a href="#grammar">Statements</a>
                        <a href="#operators">Operators</a>
                        <a href="#architecture">Architecture</a>
                        <a href="#build">Build and Run</a>
                    </nav>
                </aside>
                <article className="docs-content">
                    <h1>Mini Language Documentation</h1>
                    <p className="docs-lead">
                        Required language for the Compiler Construction Lab project.
                        <Link href="/playground" style={{ color: "var(--cyan)" }}> Open the Playground &rarr;</Link>
                    </p>
                    <section id="language" className="docs-section">
                        <h2>1. Types and Literals</h2>
                        <p><code className="inline-code">int</code>, <code className="inline-code">float</code>, and <code className="inline-code">bool</code> are the supported types.</p>
                        <pre>{`int count;
float ratio;
bool active;

count = 10;
ratio = 3.14;
active = true;`}</pre>
                    </section>
                    <section id="grammar" className="docs-section">
                        <h2>2. Statements</h2>
                        <p>Declarations, assignments, print statements, if/else, while, nested braces, and semicolon terminators.</p>
                        <pre>{`while (count > 0) {
    count = count - 1;
}

if (active == true) {
    print count;
} else {
    print ratio;
}`}</pre>
                    </section>
                    <section id="operators" className="docs-section">
                        <h2>3. Operators</h2>
                        <p>Arithmetic: <code className="inline-code">+ - * / %</code></p>
                        <p>Relational: <code className="inline-code">&lt; &gt; &lt;= &gt;= == !=</code></p>
                        <p>Logical: <code className="inline-code">&amp;&amp; || !</code></p>
                    </section>
                    <section id="architecture" className="docs-section">
                        <h2>4. Compiler Architecture</h2>
                        <p>The source passes through lexer, parser/AST, symbol table and semantic analysis, then Three Address Code generation.</p>
                    </section>
                    <section id="build" className="docs-section">
                        <h2>5. Build and Run</h2>
                        <pre>{`mingw32-make
./compiler.exe examples/manual.nkt
./compiler.exe --emit examples/manual.nkt
./compiler.exe --json examples/manual.nkt
mingw32-make test`}</pre>
                    </section>
                </article>
            </div>
            <Footer />
        </>
    );
}
