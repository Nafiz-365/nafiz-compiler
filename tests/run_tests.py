#!/usr/bin/env python3
"""
run_tests.py - the regression suite for the mini-language compiler.

Usage:
    python tests/run_tests.py [path-to-compiler-binary]

Part 1 - human-readable output:
    For every tests/<category>/*.mc file there is a sibling .expected
    file holding the exact stdout the compiler must produce.  Exit codes
    are checked too: 0 for programs in `valid`, 1 for error categories.

Part 2 - --json output:
    Every test is also run with `--json` and the reply must be valid
    JSON with the documented shape:
        { success, errors[], ast, symbol_table[], tac[] }
    plus: success == (category == "valid"), errors non-empty for error
    categories, tac empty whenever compilation failed, and matching
    exit codes.

Categories:
    valid            -> must compile cleanly (exit 0)
    lexical_errors   -> must report lexical errors  (exit 1)
    syntax_errors    -> must report syntax errors   (exit 1)
    semantic_errors  -> must report semantic errors (exit 1)

Exit status: 0 when every test passes, 1 otherwise.
"""
import json
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent
PROJECT = ROOT.parent

CATEGORIES = ["valid", "lexical_errors", "syntax_errors", "semantic_errors"]


def default_binary():
    name = "compiler.exe" if sys.platform == "win32" else "compiler"
    return str(PROJECT / name)


def normalize(text):
    """Ignore CRLF/LF differences so tests work on any platform."""
    return text.replace("\r\n", "\n")


def run(binary, args):
    return subprocess.run(
        [binary] + args,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )


def check_human_output(binary, failures):
    """Part 1: diff stdout against the .expected files."""
    passed = failed = 0

    for category in CATEGORIES:
        cat_dir = ROOT / category
        if not cat_dir.is_dir():
            continue
        sources = sorted(cat_dir.glob("*.mc"))
        if not sources:
            continue
        print(f"--- {category} ---")
        for src in sources:
            expected_file = src.with_suffix(".expected")
            if not expected_file.exists():
                failed += 1
                failures.append(f"{category}/{src.name}: missing .expected file")
                print(f"  FAIL {src.name} (missing .expected)")
                continue

            proc = run(binary, [str(src)])
            got = normalize(proc.stdout + proc.stderr)
            want = normalize(expected_file.read_text(encoding="utf-8"))

            want_rc = 0 if category == "valid" else 1
            rc_ok = proc.returncode == want_rc
            out_ok = got == want

            if rc_ok and out_ok:
                passed += 1
                print(f"  PASS {src.name}")
            else:
                failed += 1
                failures.append(f"{category}/{src.name}")
                print(f"  FAIL {src.name}")
                if not rc_ok:
                    print(f"       exit code {proc.returncode}, expected {want_rc}")
                if not out_ok:
                    print("       output differs from .expected:")
                    got_lines = got.splitlines()
                    want_lines = want.splitlines()
                    for i in range(max(len(got_lines), len(want_lines))):
                        g = got_lines[i] if i < len(got_lines) else "<none>"
                        w = want_lines[i] if i < len(want_lines) else "<none>"
                        if g != w:
                            print(f"         line {i + 1}:")
                            print(f"           expected: {w!r}")
                            print(f"           actual:   {g!r}")
    return passed, failed


def check_json_output(binary, failures):
    """Part 2: --json replies must parse and have the documented shape."""
    passed = failed = 0

    print("--- json output ---")
    for category in CATEGORIES:
        cat_dir = ROOT / category
        if not cat_dir.is_dir():
            continue
        for src in sorted(cat_dir.glob("*.mc")):
            proc = run(binary, ["--json", str(src)])
            label = f"{category}/{src.name}"
            problems = []

            try:
                data = json.loads(proc.stdout)
            except json.JSONDecodeError as exc:
                problems.append(f"invalid JSON: {exc}")
                data = None

            if data is not None:
                want_ok = category == "valid"
                if not isinstance(data.get("success"), bool):
                    problems.append("'success' is not a boolean")
                elif data["success"] != want_ok:
                    problems.append(
                        f"success={data['success']}, expected {want_ok}")

                for key, typ in (("errors", list), ("symbol_table", list),
                                 ("tac", list)):
                    if not isinstance(data.get(key), typ):
                        problems.append(f"'{key}' is not an array")
                if not isinstance(data.get("ast"), str):
                    problems.append("'ast' is not a string")

                if not want_ok:
                    if not data.get("errors"):
                        problems.append("no errors reported")
                    elif data.get("tac"):
                        problems.append("TAC emitted despite errors")
                    for err in data.get("errors", []):
                        if not isinstance(err, dict) or \
                           set(err) != {"phase", "line", "message"} or \
                           err["phase"] not in ("lexical", "syntax", "semantic") or \
                           not isinstance(err["line"], int) or \
                           not isinstance(err["message"], str):
                            problems.append(f"malformed error entry: {err!r}")
                else:
                    if not data.get("tac"):
                        problems.append("valid program produced no TAC")
                    if not data.get("ast"):
                        problems.append("valid program produced no AST")
                    for sym in data.get("symbol_table", []):
                        if set(sym) != {"name", "type", "scope", "line_declared"}:
                            problems.append(f"malformed symbol entry: {sym!r}")

                want_rc = 0 if want_ok else 1
                if proc.returncode != want_rc:
                    problems.append(
                        f"exit code {proc.returncode}, expected {want_rc}")

            if problems:
                failed += 1
                failures.append(f"json {label}")
                print(f"  FAIL {label}")
                for p in problems:
                    print(f"       {p}")
            else:
                passed += 1
                print(f"  PASS {label}")
    return passed, failed


def main():
    binary = sys.argv[1] if len(sys.argv) > 1 else default_binary()
    if not pathlib.Path(binary).exists():
        print(f"error: compiler binary not found: {binary}")
        print("hint: run `make` first (or pass the binary path as argv[1])")
        return 2

    failures = []
    h_pass, h_fail = check_human_output(binary, failures)
    print()
    j_pass, j_fail = check_json_output(binary, failures)
    passed, failed = h_pass + j_pass, h_fail + j_fail

    print()
    print(f"total: {passed + failed}, passed: {passed}, failed: {failed}")
    if failures:
        print("failing tests:")
        for f in failures:
            print(f"  - {f}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
