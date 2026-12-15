#!/usr/bin/env python3
"""Fills {{file:NAME}} placeholders in docs/*.tmpl.md with the REAL captured bytes from firmware_kit/examples
(CRLF shown as literal \\r\\n so the exact bytes are visible). Usage: python tools/gen_docs.py"""
import re
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
EX = ROOT / "firmware_kit" / "examples"
def sub(m):
    t = (EX / m.group(1)).read_bytes().decode("utf-8", "replace")
    return t.replace("\r\n", "\\r\\n\n").rstrip("\n")
for tmpl in (ROOT / "docs").glob("*.tmpl.md"):
    out = tmpl.with_name(tmpl.name.replace(".tmpl", ""))
    out.write_text(re.sub(r"\{\{file:([^}]+)\}\}", sub, tmpl.read_text(encoding="utf-8")), encoding="utf-8")
    print("wrote", out.name)
