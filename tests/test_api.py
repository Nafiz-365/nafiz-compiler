#!/usr/bin/env python3
"""
test_api.py - tests for the Flask backend (web/app.py).

Uses Flask's built-in test client, so no server needs to be running.
The compiler binary must already be built (`make` first).

Usage:
    python tests/test_api.py [path-to-compiler-binary]

Exit status: 0 when every check passes, 1 otherwise.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent
PROJECT = ROOT.parent
sys.path.insert(0, str(PROJECT))

# Point the backend at the right binary BEFORE importing web.app.
_default_bin = "compiler.exe" if sys.platform == "win32" else "compiler"
if len(sys.argv) > 1:
    import os
    os.environ["COMPILER_PATH"] = str(pathlib.Path(sys.argv[1]).resolve())

from web.app import app  # noqa: E402  (needs COMPILER_PATH set first)

passed = failed = 0


def check(name, cond, detail=""):
    global passed, failed
    if cond:
        passed += 1
        print(f"  PASS {name}")
    else:
        failed += 1
        print(f"  FAIL {name} {detail}")


client = app.test_client()

# ---- frontend routes -------------------------------------------------------
r = client.get("/")
html = r.get_data(as_text=True)
check("GET / serves the IDE", r.status_code == 200 and "MiniLang" in html)

for asset in ("style.css", "app.js"):
    r = client.get(f"/static/{asset}")
    check(f"GET /static/{asset}", r.status_code == 200 and len(r.data) > 100)

# ---- compile: valid program ------------------------------------------------
r = client.post("/api/compile", json={"code": "int a = 1;\nint b = 2;\nprint a + b;\n"})
d = r.get_json()
check("valid: 200", r.status_code == 200, f"got {r.status_code}")
check("valid: success", d and d.get("success") is True)
check("valid: no errors", d and d.get("errors") == [])
check("valid: TAC non-empty", d and len(d.get("tac", [])) > 0)
check("valid: symbol table",
      d and [s["name"] for s in d.get("symbol_table", [])] == ["a", "b"])
check("valid: AST starts with Program",
      d and d.get("ast", "").startswith("Program"))
check("valid: exit-code invisible (200, not 500)", r.status_code == 200)

# ---- compile: each error phase ---------------------------------------------
phases = [
    ("lexical",  "int x = 1;\nprint 1$;\n"),
    ("syntax",   "int x = 5\nprint x;\n"),
    ("semantic", "int x = 1;\nprint y;\n"),
]
for phase, code in phases:
    r = client.post("/api/compile", json={"code": code})
    d = r.get_json()
    errs = d.get("errors", []) if d else []
    check(f"{phase}: success false", d and d.get("success") is False)
    check(f"{phase}: error reported",
          any(e.get("phase") == phase for e in errs), str(errs))
    check(f"{phase}: error shape",
          all(set(e) == {"phase", "line", "message"} for e in errs))
    check(f"{phase}: no TAC", d and d.get("tac") == [])

# ---- bad requests -----------------------------------------------------------
r = client.post("/api/compile", json={})
check("missing code -> 400", r.status_code == 400, f"got {r.status_code}")
r = client.post("/api/compile", json={"code": 123})
check("non-string code -> 400", r.status_code == 400, f"got {r.status_code}")
r = client.post("/api/compile", data="not json",
                content_type="text/plain")
check("non-JSON body -> 400", r.status_code == 400, f"got {r.status_code}")

# ---- empty program -----------------------------------------------------------
r = client.post("/api/compile", json={"code": ""})
d = r.get_json()
check("empty code: handled", r.status_code == 200 and d
      and d.get("success") is False and d.get("errors"))

# ---- temp files are deleted -------------------------------------------------
import tempfile, time  # noqa: E402
stray = [p for p in pathlib.Path(tempfile.gettempdir()).glob("*.mc")
         if time.time() - p.stat().st_mtime < 60]
check("temp .mc files cleaned up", not stray, str(stray))

print()
print(f"total: {passed + failed}, passed: {passed}, failed: {failed}")
sys.exit(1 if failed else 0)
