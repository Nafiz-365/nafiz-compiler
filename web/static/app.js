/* ==========================================================================
   app.js — MiniLang Web IDE frontend (vanilla JS, no dependencies)

   Responsibilities:
     * keep the line-number gutter in sync with the textarea
     * tab switching
     * preset example programs (valid / lexical / syntax / semantic)
     * POST { code } to /api/compile and render the JSON reply:
         - TAC output (with light syntax colouring)
         - AST (pre-formatted, as the compiler sent it)
         - symbol table (HTML table)
         - errors (phase + line + message)
   ========================================================================== */

"use strict";

/* ---------------------------------------------------------------------------
   Preset examples shown in the dropdown (one per error category).
   --------------------------------------------------------------------------- */
const EXAMPLES = {
  valid: `// Valid program: while-loop + if/else + nested block.
int i = 0;
int sum = 0;
while (i < 5) {
    i = i + 1;
    sum = sum + i;
}
print sum;

if (sum > 10) {
    int bonus = 2;
    print sum + bonus;
} else {
    print 0;
}

{
    int x = 1;
    {
        int x = 2;
        print x;      // shadowed: prints 2
    }
    print x;          // prints 1
}
`,

  lexical: `// Lexical errors: '$' and '@' are not valid characters.
int x = 5;
print 1$;
print 2@;
`,

  syntax: `// Syntax error: missing semicolon after the declaration.
int x = 5
print x;
`,

  semantic: `// Semantic errors:
//   line 4 - type mismatch (bool declared, float value)
//   line 5 - undeclared variable
//   line 7 - redeclaration in the same scope
bool b = 5 + 3.2;
print missing;
int n = 1;
int n = 2;
`,
};

/* ---------------------------------------------------------------------------
   Small DOM helpers
   --------------------------------------------------------------------------- */
const $ = (sel) => document.querySelector(sel);

const codeEl  = $("#code");
const gutter  = $("#gutter");
const status  = $("#status");
const btn     = $("#compile-btn");
const errBadge = $("#err-badge");

/* ---------------------------------------------------------------------------
   Editor: line numbers
   --------------------------------------------------------------------------- */
function renderGutter() {
  const lines = codeEl.value.split("\n").length;
  let out = "";
  for (let i = 1; i <= lines; i++) out += i + "\n";
  gutter.textContent = out;
  // keep gutter scrolled together with the textarea
  gutter.scrollTop = codeEl.scrollTop;
}

codeEl.addEventListener("input", renderGutter);
codeEl.addEventListener("scroll", () => { gutter.scrollTop = codeEl.scrollTop; });

/* Tab key inserts 4 spaces instead of leaving the field. */
codeEl.addEventListener("keydown", (e) => {
  if (e.key === "Tab") {
    e.preventDefault();
    const s = codeEl.selectionStart;
    codeEl.setRangeText("    ", s, codeEl.selectionEnd, "end");
    renderGutter();
  }
});

/* ---------------------------------------------------------------------------
   Tabs
   --------------------------------------------------------------------------- */
document.querySelectorAll(".tab").forEach((tab) => {
  tab.addEventListener("click", () => activateTab(tab.dataset.tab));
});

function activateTab(name) {
  document.querySelectorAll(".tab").forEach((t) =>
    t.classList.toggle("active", t.dataset.tab === name));
  document.querySelectorAll(".tab-panel").forEach((p) =>
    p.classList.toggle("active", p.id === "panel-" + name));
}

/* ---------------------------------------------------------------------------
   Status pill
   --------------------------------------------------------------------------- */
function setStatus(kind, text) {
  status.className = "status " + kind;
  status.textContent = text;
}

/* ---------------------------------------------------------------------------
   Renderers
   --------------------------------------------------------------------------- */

/* Escape text before it goes into innerHTML. */
function esc(s) {
  return String(s)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
}

/* TAC with light colouring: labels, keywords, temporaries. */
function renderTac(tac) {
  if (!tac || tac.length === 0) {
    return `<span class="placeholder">No TAC generated (compilation failed).</span>`;
  }
  return tac.map((raw) => {
    let line = esc(raw);
    // label definitions at line start:  L1:
    line = line.replace(/^(\w+):/, '<span class="tac-label">$1:</span>');
    // keywords
    line = line.replace(/\b(ifFalse|goto|print)\b/g,
                        '<span class="tac-kw">$1</span>');
    // temporaries t1, t2, ...
    line = line.replace(/\bt\d+\b/g, (m) => `<span class="tac-temp">${m}</span>`);
    return `<span class="tac-line">${line}</span>`;
  }).join("");
}

/* Symbol table as a clean HTML table. */
function renderSymbolTable(symbols) {
  if (!symbols || symbols.length === 0) {
    return `<span class="placeholder">No symbols recorded (compilation failed).</span>`;
  }
  const rows = symbols.map((s) => `
    <tr>
      <td>${esc(s.name)}</td>
      <td><span class="type-tag type-${esc(s.type)}">${esc(s.type)}</span></td>
      <td class="num">${s.scope}</td>
      <td class="num">${s.line_declared}</td>
    </tr>`).join("");

  return `
    <table class="sym-table">
      <thead>
        <tr>
          <th>Name</th><th>Type</th><th>Scope</th><th>Line declared</th>
        </tr>
      </thead>
      <tbody>${rows}</tbody>
    </table>`;
}

/* Errors: phase chip + line chip + message. */
function renderErrors(errors) {
  if (!errors || errors.length === 0) {
    return `<div class="err-ok">&#10003; No errors — compilation successful.</div>`;
  }
  return errors.map((e) => {
    const line = e.line > 0 ? e.line : "&mdash;";
    return `
      <div class="err-item">
        <span class="err-line">line ${line}</span>
        <span class="err-phase phase-${esc(e.phase)}">${esc(e.phase)}</span>
        <span class="err-msg">${esc(e.message)}</span>
      </div>`;
  }).join("");
}

/* ---------------------------------------------------------------------------
   Compile!
   --------------------------------------------------------------------------- */
async function compile() {
  const code = codeEl.value;
  btn.disabled = true;
  setStatus("busy", "compiling…");

  // Show something immediately so the user sees progress on every tab.
  $("#tac-out").innerHTML = `<span class="placeholder">compiling…</span>`;
  $("#ast-out").innerHTML = `<span class="placeholder">compiling…</span>`;
  $("#sym-out").innerHTML = `<span class="placeholder">compiling…</span>`;
  $("#err-out").innerHTML = `<span class="placeholder">compiling…</span>`;

  let data;
  try {
    const resp = await fetch("/api/compile", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ code }),
    });
    data = await resp.json();
  } catch (err) {
    data = {
      success: false,
      errors: [{ phase: "server", line: 0,
                 message: "network error: " + err.message }],
      ast: "", symbol_table: [], tac: [],
    };
  }

  btn.disabled = false;

  const errors = Array.isArray(data.errors) ? data.errors : [];
  const ok = data.success === true;

  // ---- fill the panels ----------------------------------------------
  $("#tac-out").innerHTML = renderTac(data.tac);
  $("#ast-out").textContent = data.ast || "";      // plain text, keep newlines
  $("#sym-out").innerHTML = renderSymbolTable(data.symbol_table);
  $("#err-out").innerHTML = renderErrors(errors);

  // error badge
  if (errors.length > 0) {
    errBadge.textContent = errors.length;
    errBadge.classList.remove("hidden");
  } else {
    errBadge.classList.add("hidden");
  }

  // ---- status + default tab -----------------------------------------
  if (ok) {
    setStatus("ok", "0 errors");
    activateTab("tac");                 // success → show TAC first
  } else {
    const counts = { lexical: 0, syntax: 0, semantic: 0, server: 0 };
    errors.forEach((e) => { counts[e.phase] = (counts[e.phase] || 0) + 1; });
    const parts = Object.entries(counts)
      .filter(([, n]) => n > 0)
      .map(([p, n]) => `${n} ${p}`)
      .join(", ");
    setStatus("error", parts || "failed");
    activateTab("err");                 // failure → show errors first
  }
}

btn.addEventListener("click", compile);

/* Ctrl/Cmd+Enter also compiles. */
codeEl.addEventListener("keydown", (e) => {
  if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
    e.preventDefault();
    compile();
  }
});

/* ---------------------------------------------------------------------------
   Example dropdown
   --------------------------------------------------------------------------- */
$("#example-select").addEventListener("change", (e) => {
  const key = e.target.value;
  if (!key || !EXAMPLES[key]) return;
  codeEl.value = EXAMPLES[key];
  renderGutter();
  compile();
});

/* ---------------------------------------------------------------------------
   Boot: start with the valid example so the IDE is never empty.
   --------------------------------------------------------------------------- */
codeEl.value = EXAMPLES.valid;
renderGutter();
setStatus("idle", "ready");
