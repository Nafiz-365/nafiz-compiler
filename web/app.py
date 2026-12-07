#!/usr/bin/env python3
"""
Flask backend for the mini-language Web IDE.

Routes
------
GET  /                  -> the browser IDE (web/static/index.html)
POST /api/compile       -> { "code": "..." }  in, compiler --json reply out

The endpoint writes the submitted source to a *safe* temporary .mc file,
runs the CLI compiler on it with a 5 second timeout, always deletes the
temp file, and returns the compiler's JSON document unchanged (so the
frontend speaks one protocol).  Server-side problems are reported in the
same envelope with phase "server" so the UI can render them uniformly.

Run locally:   python web/app.py        (or `make web`)
Production:    gunicorn --bind 0.0.0.0:$PORT web.app:app
"""
import json
import os
import pathlib
import subprocess
import tempfile

from flask import Flask, jsonify, request, send_from_directory

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
BASE_DIR = pathlib.Path(__file__).resolve().parent.parent   # repo root
_DEFAULT_BIN = "compiler.exe" if os.name == "nt" else "compiler"
# The binary built by `make` sits at the repo root; override with
# COMPILER_PATH if it lives somewhere else.
COMPILER_PATH = os.environ.get("COMPILER_PATH", str(BASE_DIR / _DEFAULT_BIN))

COMPILE_TIMEOUT = 5          # seconds, required by the spec
MAX_CODE_BYTES = 100_000     # reject absurd payloads before touching disk

app = Flask(__name__)        # static_folder defaults to web/static


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def error_envelope(message, phase="server"):
    """The same JSON shape the compiler emits, for server-side failures."""
    return {
        "success": False,
        "errors": [{"phase": phase, "line": 0, "message": message}],
        "ast": "",
        "symbol_table": [],
        "tac": [],
    }


# ---------------------------------------------------------------------------
# Routes
# ---------------------------------------------------------------------------
@app.get("/")
def index():
    """Serve the single-page IDE."""
    return send_from_directory(app.static_folder, "index.html")


@app.post("/api/compile")
def compile_code():
    # ---- validate the request -------------------------------------
    payload = request.get_json(silent=True)
    if payload is None or not isinstance(payload.get("code"), str):
        return jsonify(error_envelope(
            'bad request: expected JSON body {"code": "..."}')), 400

    code = payload["code"]
    if len(code.encode("utf-8")) > MAX_CODE_BYTES:
        return jsonify(error_envelope(
            f"code too large (limit {MAX_CODE_BYTES} bytes)")), 413

    # ---- write a safe temporary .mc file --------------------------
    tmp_path = None
    try:
        with tempfile.NamedTemporaryFile(
                mode="w", suffix=".mc", delete=False,
                encoding="utf-8", newline="\n") as fh:
            fh.write(code)
            tmp_path = fh.name

        # ---- run the compiler (5s timeout) ------------------------
        proc = subprocess.run(
            [COMPILER_PATH, "--json", tmp_path],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=COMPILE_TIMEOUT,
            cwd=str(BASE_DIR),
        )
    except subprocess.TimeoutExpired:
        return jsonify(error_envelope(
            f"compilation timed out after {COMPILE_TIMEOUT} seconds")), 504
    except OSError as exc:
        return jsonify(error_envelope(
            f"cannot run compiler '{COMPILER_PATH}': {exc}")), 500
    finally:
        # ---- always delete the temp file --------------------------
        if tmp_path:
            try:
                os.unlink(tmp_path)
            except OSError:
                pass

    # ---- the compiler speaks JSON; pass it through ----------------
    try:
        result = json.loads(proc.stdout)
    except json.JSONDecodeError:
        detail = (proc.stderr or proc.stdout or "").strip()[:500]
        return jsonify(error_envelope(
            f"compiler produced invalid JSON (exit {proc.returncode}): "
            f"{detail}")), 500

    if not isinstance(result, dict):
        return jsonify(error_envelope("compiler returned unexpected JSON")), 500

    # A compile error is a *successful API call*; only exit code 2 means
    # the driver itself failed (missing file, bad usage, ...).
    if proc.returncode not in (0, 1):
        return jsonify(error_envelope(
            f"compiler failed with exit code {proc.returncode}")), 500

    return jsonify(result)


# ---------------------------------------------------------------------------
# Local development server
# ---------------------------------------------------------------------------
if __name__ == "__main__":
    port = int(os.environ.get("PORT", 5000))
    print(f"MiniLang Web IDE  ->  http://127.0.0.1:{port}")
    print(f"compiler binary   ->  {COMPILER_PATH}")
    app.run(host="127.0.0.1", port=port, debug=False)
