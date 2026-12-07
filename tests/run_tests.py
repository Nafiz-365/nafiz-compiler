#!/usr/bin/env python3
"""
run_tests.py - the regression suite for the mini-language compiler.

Usage:
    python tests/run_tests.py [path-to-compiler-binary]

For every tests/<category>/*.naf file there is a sibling .expected file
holding the exact stdout the compiler must produce.  The runner also
checks exit codes: 0 for programs in `valid`, 1 for every error category.

Categories:
    valid            -> must compile cleanly (exit 0)
    lexical_errors   -> must report lexical errors  (exit 1)
    syntax_errors    -> must report syntax errors   (exit 1)
    semantic_errors  -> must report semantic errors (exit 1)

Exit status: 0 when every test passes, 1 otherwise.
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent
PROJECT = ROOT.parent

CATEGORIES = ["valid", "lexical_errors", "syntax_errors", "semantic_errors"]


def default_binary():
    name = "nafizc.exe" if sys.platform == "win32" else "nafizc"
    return str(PROJECT / name)


def normalize(text):
    """Ignore CRLF/LF differences so tests work on any platform."""
    return text.replace("\r\n", "\n")


def main():
    binary = sys.argv[1] if len(sys.argv) > 1 else default_binary()
    if not pathlib.Path(binary).exists():
        print(f"error: compiler binary not found: {binary}")
        print("hint: run `make` first (or pass the binary path as argv[1])")
        return 2

    passed = failed = 0
    failures = []

    for category in CATEGORIES:
        cat_dir = ROOT / category
        if not cat_dir.is_dir():
            continue
        sources = sorted(cat_dir.glob("*.naf"))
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

            proc = subprocess.run(
                [binary, str(src)],
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
            )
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
