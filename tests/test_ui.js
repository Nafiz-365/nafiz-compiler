/* test_ui.js — load web/static/app.js against a tiny DOM shim and
 * verify it boots, renders the gutter, and produces correct panel HTML
 * from a mocked /api/compile response.
 *
 * Requires Node (optional test):   node tests/test_ui.js
 */
const fs = require('fs');
const path = require('path');
const vm = require('vm');

const base = path.join(__dirname, '..', 'web', 'static') + path.sep;
const js = fs.readFileSync(base + 'app.js', 'utf8');

// ---- tiny DOM shim --------------------------------------------------------
function makeEl(id) {
  const listeners = {};
  return {
    id,
    value: '',
    textContent: '',
    innerHTML: '',
    dataset: {},
    disabled: false,
    scrollTop: 0,
    className: '',
    classList: {
      _s: new Set(),
      add(c) { this._s.add(c); },
      remove(c) { this._s.delete(c); },
      toggle(c, force) { force ? this._s.add(c) : this._s.delete(c); },
      contains(c) { return this._s.has(c); },
    },
    addEventListener(ev, fn) { (listeners[ev] ||= []).push(fn); },
    _fire(ev, e) { (listeners[ev] || []).forEach(fn => fn(e)); },
    setRangeText() {},
    querySelector: () => makeEl('nested'),
  };
}

const els = {};
const get = (sel) => {
  const id = sel.replace(/^#/, '');
  if (!els[id]) els[id] = makeEl(id);
  return els[id];
};

// tab elements the querySelectorAll(".tab") loop needs
const tabNames = ['tac', 'ast', 'sym', 'err'];
const tabs = tabNames.map(t => { const e = makeEl('tab-' + t); e.dataset.tab = t; return e; });
const panels = tabNames.map(t => { const e = makeEl('panel-' + t); e.id = 'panel-' + t; return e; });

const sandbox = {
  console,
  document: {
    querySelector: get,
    querySelectorAll: (sel) => sel === '.tab' ? tabs : sel === '.tab-panel' ? panels : [],
  },
  fetch: async (url, opts) => {
    sandbox._lastFetch = { url, opts, body: JSON.parse(opts.body) };
    return {
      json: async () => MOCK_RESPONSE,
    };
  },
  JSON, String, Object, Array, Set, Error,
};
sandbox.window = sandbox;

let MOCK_RESPONSE = {};

// ---- run app.js -----------------------------------------------------------
vm.createContext(sandbox);
try {
  vm.runInContext(js, sandbox, { filename: 'app.js' });
  console.log('PASS app.js booted without throwing');
} catch (e) {
  console.log('FAIL app.js boot: ' + e.stack);
  process.exit(1);
}

// boot side-effects
const gutter = get('#gutter');
const code = get('#code');
const status = get('#status');
console.log(code.value.includes('while (i < 5)')
  ? 'PASS default example loaded'
  : 'FAIL default example not loaded');
console.log(gutter.textContent.split('\n').length > 5
  ? 'PASS gutter rendered (' + gutter.textContent.trim().split('\n').length + ' lines)'
  : 'FAIL gutter empty');
console.log(status.textContent === 'ready'
  ? 'PASS status ready' : 'FAIL status: ' + status.textContent);

// ---- compile with a valid-program response --------------------------------
MOCK_RESPONSE = {
  success: true,
  errors: [],
  ast: 'Program\n  VarDecl int a (line 1)\n    IntLit 1\n',
  symbol_table: [{ name: 'a', type: 'int', scope: 0, line_declared: 1 }],
  tac: ['a = 1', 'print a', 'L1:', 'ifFalse t1 goto L2'],
};

(async () => {
  get('#compile-btn')._fire('click');
  await new Promise(r => setTimeout(r, 20));

  const body = sandbox._lastFetch.body;
  console.log(body.code.includes('while (i < 5)')
    ? 'PASS POST body carries editor code'
    : 'FAIL POST body wrong: ' + JSON.stringify(body).slice(0, 80));

  const tac = get('#tac-out').innerHTML;
  console.log(tac.includes('a = 1') && tac.includes('tac-label')
    ? 'PASS TAC rendered with label colouring'
    : 'FAIL TAC render: ' + tac.slice(0, 120));
  console.log(tac.includes('tac-kw') && tac.includes('tac-temp')
    ? 'PASS TAC keywords/temps coloured'
    : 'FAIL TAC colouring missing');

  console.log(get('#ast-out').textContent.includes('VarDecl int a')
    ? 'PASS AST rendered as text'
    : 'FAIL AST: ' + get('#ast-out').textContent.slice(0, 60));

  const sym = get('#sym-out').innerHTML;
  console.log(sym.includes('sym-table') && sym.includes('type-int')
    ? 'PASS symbol table rendered'
    : 'FAIL symbol table: ' + sym.slice(0, 120));

  console.log(get('#err-out').innerHTML.includes('No errors')
    ? 'PASS errors panel shows success'
    : 'FAIL errors panel');
  console.log(status.textContent === '0 errors'
    ? 'PASS status ok' : 'FAIL status: ' + status.textContent);
  const tacPanel = panels.find(p => p.id === 'panel-tac');
  console.log(tacPanel.classList.contains('active')
    ? 'PASS switched to TAC tab on success'
    : 'FAIL tab switch');

  // ---- compile with an error response ------------------------------------
  MOCK_RESPONSE = {
    success: false,
    errors: [{ phase: 'semantic', line: 5, message: "undeclared variable 'y'" }],
    ast: 'Program\n', symbol_table: [], tac: [],
  };
  get('#compile-btn')._fire('click');
  await new Promise(r => setTimeout(r, 20));

  const err = get('#err-out').innerHTML;
  console.log(err.includes('line 5') && err.includes('phase-semantic')
    && err.includes('undeclared variable')
    ? 'PASS error item rendered with line + phase chips'
    : 'FAIL error render: ' + err.slice(0, 200));
  console.log(get('#tac-out').innerHTML.includes('No TAC')
    ? 'PASS TAC panel shows empty-state on failure'
    : 'FAIL TAC empty-state');
  console.log(status.textContent === '1 semantic'
    ? 'PASS status counts phases: ' + status.textContent
    : 'FAIL status: ' + status.textContent);
  const errPanel = panels.find(p => p.id === 'panel-err');
  console.log(errPanel.classList.contains('active')
    ? 'PASS switched to Errors tab on failure'
    : 'FAIL tab switch on error');
  // real DOM coerces textContent to a string; the shim stores the raw number
  console.log(String(get('#err-badge').textContent) === '1'
    && !get('#err-badge').classList.contains('hidden')
    ? 'PASS error badge shows count'
    : 'FAIL badge');

  // ---- example dropdown ---------------------------------------------------
  const sel = get('#example-select');
  sel.value = 'semantic';
  sel._fire('change', { target: sel });
  await new Promise(r => setTimeout(r, 10));
  console.log(sandbox._lastFetch.body.code.includes('bool b = 5 + 3.2')
    ? 'PASS dropdown loads preset + auto-compiles'
    : 'FAIL dropdown preset: ' + sandbox._lastFetch.body.code.slice(0, 60));
})();
