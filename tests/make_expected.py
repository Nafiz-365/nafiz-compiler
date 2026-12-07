#!/usr/bin/env python3
"""One-shot helper: regenerate tests/*/*.expected from the current binary."""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent
PROJECT = ROOT.parent
BIN = str(PROJECT / ("compiler.exe" if sys.platform == "win32" else "compiler"))

for src in sorted(ROOT.rglob("*.mc")):
    proc = subprocess.run([BIN, str(src)], capture_output=True,
                          text=True, encoding="utf-8", errors="replace")
    out = (proc.stdout + proc.stderr).replace("\r\n", "\n")
    dst = src.with_suffix(".expected")
    dst.write_text(out, encoding="utf-8", newline="\n")
    print(f"{dst.relative_to(ROOT)}  (exit {proc.returncode})")
