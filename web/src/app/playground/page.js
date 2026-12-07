"use client";

import { useCallback, useEffect, useRef, useState } from "react";

const PRESETS = {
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

function renderBytecodeTokens(line) {
  if (/^(fn |main:)/.test(line)) {
    return <span className="tac-label">{line}</span>;
  }
  const m = line.match(/^(\d{4}:)\s+([A-Z0-9_]+)(.*)$/);
  if (m) {
    return (
      <>
        <span className="tac-ln-inline">{m[1]} </span>
        <span className="tac-kw">{m[2]}</span>
        <span className="tac-temp">{m[3]}</span>
      </>
    );
  }
  return line;
}

export default function PlaygroundPage() {
  const [presetKey, setPresetKey] = useState("showcase");
  const [code, setCode] = useState(PRESETS.showcase.code);
  const [activeTab, setActiveTab] = useState("output");
  const [compiling, setCompiling] = useState(false);
  const [status, setStatus] = useState({ kind: "idle", text: "ready" });
  const [result, setResult] = useState(null);

  const textareaRef = useRef(null);
  const gutterRef = useRef(null);

  const lineCount = code.split("\n").length;
  const lineNumbers = Array.from({ length: lineCount }, (_, i) => i + 1).join(
    "\n"
  );

  const syncScroll = useCallback(() => {
    if (gutterRef.current && textareaRef.current) {
      gutterRef.current.scrollTop = textareaRef.current.scrollTop;
    }
  }, []);

  const compileAndRun = useCallback(async (sourceText) => {
    setCompiling(true);
    setStatus({ kind: "busy", text: "running..." });

    let data;
    try {
      const resp = await fetch("/api/compile", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ code: sourceText }),
      });
      data = await resp.json();
    } catch (err) {
      data = {
        success: false,
        errors: [
          {
            phase: "server",
            line: 0,
            message:
              err instanceof Error ? err.message : "Network request failed.",
          },
        ],
        ast: "",
        symbol_table: [],
        tac: [],
        output: "",
      };
    }

    setCompiling(false);
    setResult(data);

    const errors = Array.isArray(data.errors) ? data.errors : [];
    if (data.success === true) {
      setStatus({ kind: "ok", text: "ran cleanly" });
      setActiveTab("output");
    } else {
      const counts = {};
      for (const e of errors) {
        counts[e.phase] = (counts[e.phase] || 0) + 1;
      }
      const summary = Object.entries(counts)
        .map(([phase, n]) => `${n} ${phase}`)
        .join(", ");
      setStatus({ kind: "error", text: summary || "failed" });
      setActiveTab("errors");
    }
  }, []);

  useEffect(() => {
    compileAndRun(PRESETS.showcase.code);
  }, [compileAndRun]);

  const handlePresetChange = (e) => {
    const key = e.target.value;
    setPresetKey(key);
    if (PRESETS[key]) {
      setCode(PRESETS[key].code);
      compileAndRun(PRESETS[key].code);
    }
  };

  const handleKeyDown = (e) => {
    if (e.key === "Tab") {
      e.preventDefault();
      const el = e.currentTarget;
      const start = el.selectionStart;
      const end = el.selectionEnd;
      const next = code.slice(0, start) + "    " + code.slice(end);
      setCode(next);
      requestAnimationFrame(() => {
        el.selectionStart = el.selectionEnd = start + 4;
      });
    } else if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
      e.preventDefault();
      compileAndRun(code);
    }
  };

  const errors = Array.isArray(result?.errors) ? result.errors : [];
  const symbols = Array.isArray(result?.symbol_table)
    ? result.symbol_table
    : [];
  const bytecode = Array.isArray(result?.tac) ? result.tac : [];
  const astText = typeof result?.ast === "string" ? result.ast : "";
  const outputText = typeof result?.output === "string" ? result.output : "";

  return (
    <div className="ide-shell">
      <div className="ide-toolbar">
        <div className="ide-title">
          <span>Nafiz-365 Playground</span>
          <span className="muted">&middot; Compiler &amp; Bytecode VM</span>
        </div>

        <div className="controls">
          <label className="preset-label">
            <span>Example</span>
            <select
              className="preset-select"
              value={presetKey}
              onChange={handlePresetChange}
            >
              {Object.entries(PRESETS).map(([key, item]) => (
                <option key={key} value={key}>
                  {item.label}
                </option>
              ))}
            </select>
          </label>

          <button
            type="button"
            className="compile-btn"
            disabled={compiling}
            onClick={() => compileAndRun(code)}
          >
            {compiling ? "Running..." : "Compile & Run"}
          </button>

          <span className={`status-pill ${status.kind}`}>{status.text}</span>
        </div>
      </div>

      <main className="panes">
        <section className="pane editor-pane">
          <div className="pane-header">
            <span>Source Editor</span>
            <code>main.nkt</code>
          </div>

          <div className="editor-wrap">
            <div ref={gutterRef} className="gutter" aria-hidden="true">
              {lineNumbers}
            </div>
            <textarea
              ref={textareaRef}
              className="code-textarea"
              value={code}
              onChange={(e) => setCode(e.target.value)}
              onScroll={syncScroll}
              onKeyDown={handleKeyDown}
              spellCheck={false}
              autoComplete="off"
              placeholder="# Write your Nafiz-365 (.nkt) program here..."
            />
          </div>

          <div className="editor-footer">
            <code>let</code> inference &middot; <code>fn</code> &middot;{" "}
            <code>struct</code> &middot; arrays <code>[]</code> &middot;{" "}
            <code>if/elif/else</code> &middot; <code>for/while</code> &middot;{" "}
            <code>Ctrl+Enter</code> to run
          </div>
        </section>

        <section className="pane result-pane">
          <nav className="tabs" role="tablist">
            <button
              type="button"
              role="tab"
              aria-selected={activeTab === "output"}
              className={`tab-btn ${activeTab === "output" ? "active" : ""}`}
              onClick={() => setActiveTab("output")}
            >
              Output
            </button>
            <button
              type="button"
              role="tab"
              aria-selected={activeTab === "bytecode"}
              className={`tab-btn ${activeTab === "bytecode" ? "active" : ""}`}
              onClick={() => setActiveTab("bytecode")}
            >
              Bytecode
            </button>
            <button
              type="button"
              role="tab"
              aria-selected={activeTab === "ast"}
              className={`tab-btn ${activeTab === "ast" ? "active" : ""}`}
              onClick={() => setActiveTab("ast")}
            >
              AST
            </button>
            <button
              type="button"
              role="tab"
              aria-selected={activeTab === "sym"}
              className={`tab-btn ${activeTab === "sym" ? "active" : ""}`}
              onClick={() => setActiveTab("sym")}
            >
              Symbol Table
            </button>
            <button
              type="button"
              role="tab"
              aria-selected={activeTab === "errors"}
              className={`tab-btn ${activeTab === "errors" ? "active" : ""}`}
              onClick={() => setActiveTab("errors")}
            >
              Errors
              {errors.length > 0 && (
                <span className="err-badge">{errors.length}</span>
              )}
            </button>
          </nav>

          <div className="tab-body">
            {activeTab === "output" && (
              <>
                {outputText ? (
                  <pre className="console-output">{outputText}</pre>
                ) : (
                  <p className="placeholder">
                    {result
                      ? result.success
                        ? "(Program finished with no printed output.)"
                        : "No output (compilation or runtime error)."
                      : "Program output appears here after execution."}
                  </p>
                )}
              </>
            )}

            {activeTab === "bytecode" && (
              <>
                {bytecode.length === 0 ? (
                  <p className="placeholder">
                    No bytecode generated (compilation failed).
                  </p>
                ) : (
                  <div className="tac-list">
                    {bytecode.map((line, idx) => (
                      <div key={idx} className="tac-line">
                        <span>{renderBytecodeTokens(line)}</span>
                      </div>
                    ))}
                  </div>
                )}
              </>
            )}

            {activeTab === "ast" && (
              <>
                {astText ? (
                  <pre className="pre-output">{astText}</pre>
                ) : (
                  <p className="placeholder">
                    No AST produced (syntax errors prevented parsing).
                  </p>
                )}
              </>
            )}

            {activeTab === "sym" && (
              <>
                {symbols.length === 0 ? (
                  <p className="placeholder">No symbols recorded.</p>
                ) : (
                  <table className="sym-table">
                    <thead>
                      <tr>
                        <th>Name</th>
                        <th>Type</th>
                        <th>Scope</th>
                        <th>Line Declared</th>
                      </tr>
                    </thead>
                    <tbody>
                      {symbols.map((sym, idx) => (
                        <tr
                          key={`${sym.name}-${sym.scope}-${sym.line_declared}-${idx}`}
                        >
                          <td>{sym.name}</td>
                          <td>
                            <span className="type-tag">{sym.type}</span>
                          </td>
                          <td>{sym.scope}</td>
                          <td>{sym.line_declared}</td>
                        </tr>
                      ))}
                    </tbody>
                  </table>
                )}
              </>
            )}

            {activeTab === "errors" && (
              <>
                {!result ? (
                  <p className="placeholder">
                    Press &ldquo;Compile &amp; Run&rdquo; to inspect
                    diagnostics.
                  </p>
                ) : errors.length === 0 ? (
                  <div className="err-ok">
                    &#10003; No errors — compiled and executed cleanly on the
                    Nafiz-365 Bytecode VM.
                  </div>
                ) : (
                  <div className="err-list">
                    {errors.map((err, idx) => (
                      <div key={idx} className="err-item">
                        <span className="err-line">
                          {err.line > 0 ? `line ${err.line}` : "line -"}
                        </span>
                        <span className={`err-phase phase-${err.phase}`}>
                          {err.phase}
                        </span>
                        <span className="err-msg">{err.message}</span>
                      </div>
                    ))}
                  </div>
                )}
              </>
            )}
          </div>
        </section>
      </main>
    </div>
  );
}
