#!/usr/bin/env python3
"""
sync_common.py - Keep standalone sketch compatibility headers synced and validate
the entire ESP32-Projects repository (syntax balance, Python AST, JSON, links).

Usage:
  python tools/sync_common.py --sync    # Copy canonical headers from common/ to sketches
  python tools/sync_common.py --check   # Verify sync, C++ balance, Python, JSON & MD links
"""

from __future__ import annotations

import argparse
import ast
import json
import re
import shutil
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parent.parent

HEADER_SRC = ROOT / "common" / "esp32_board_config.h"
HEADER_TARGETS = [
    ROOT / "BoardDoctor" / "esp32_board_config.h",
    ROOT / "FileExplorer" / "esp32_board_config.h",
    ROOT / "MacroPadBLE" / "esp32_board_config.h",
    ROOT / "OLED" / "OLED_Demoscene" / "esp32_board_config.h",
    ROOT / "PocketArcade" / "esp32_board_config.h",
    ROOT / "TelemetryHub" / "esp32_board_config.h",
    ROOT / "WiFiSpectrumAnalyzer" / "esp32_board_config.h",
]

MP_SRC_DIR = ROOT / "common" / "micropython"
MP_FILES = ["board_pins.py", "ssd1306_compat.py"]
MP_TARGETS = [ROOT / "OLED" / "lib"]

FORBIDDEN_MP_IMPORTS = {"pathlib", "dataclasses", "typing", "argparse", "subprocess"}


def sync_files() -> int:
    changed = 0
    for dst in HEADER_TARGETS:
        dst.parent.mkdir(parents=True, exist_ok=True)
        if not dst.exists() or dst.read_bytes() != HEADER_SRC.read_bytes():
            shutil.copyfile(HEADER_SRC, dst)
            print(f"[SYNC] {dst.relative_to(ROOT)}")
            changed += 1
    for target_dir in MP_TARGETS:
        target_dir.mkdir(parents=True, exist_ok=True)
        for name in MP_FILES:
            src = MP_SRC_DIR / name
            dst = target_dir / name
            if not dst.exists() or dst.read_bytes() != src.read_bytes():
                shutil.copyfile(src, dst)
                print(f"[SYNC] {dst.relative_to(ROOT)}")
                changed += 1
    print(f"[SYNC] Complete ({changed} file(s) updated).")
    return 0


def strip_cpp_comments_and_strings(code: str) -> str:
    """Replace comments, strings, chars, and R\"delim(...)delim\" with whitespace."""
    out = []
    i = 0
    n = len(code)
    while i < n:
        ch = code[i]
        nxt = code[i + 1] if i + 1 < n else ""
        # Raw string literal: R"delim(...)delim"
        if ch == "R" and nxt == '"':
            j = code.find("(", i + 2)
            if j != -1:
                delim = code[i + 2 : j]
                end_tok = ")" + delim + '"'
                k = code.find(end_tok, j + 1)
                if k != -1:
                    newlines = code[i : k + len(end_tok)].count("\n")
                    out.append("\n" * newlines)
                    i = k + len(end_tok)
                    continue
        # Line comment
        if ch == "/" and nxt == "/":
            k = code.find("\n", i)
            if k == -1:
                break
            out.append("\n")
            i = k + 1
            continue
        # Block comment
        if ch == "/" and nxt == "*":
            k = code.find("*/", i + 2)
            if k == -1:
                out.append("\n" * code[i:].count("\n"))
                break
            out.append("\n" * code[i : k + 2].count("\n"))
            i = k + 2
            continue
        # Double or single quoted literal
        if ch in ('"', "'"):
            quote = ch
            i += 1
            while i < n:
                if code[i] == "\\":
                    if i + 1 < n and code[i + 1] == "\n":
                        out.append("\n")
                    i += 2
                    continue
                if code[i] == quote:
                    i += 1
                    break
                if code[i] == "\n":
                    out.append("\n")
                i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def check_cpp_file(path: Path) -> list[str]:
    errors = []
    raw = path.read_text(encoding="utf-8", errors="replace")
    cleaned = strip_cpp_comments_and_strings(raw)

    # Check delimiter balance
    pairs = {"(": ")", "[": "]", "{": "}"}
    closing = {v: k for k, v in pairs.items()}
    stack: list[tuple[str, int]] = []
    line = 1
    for ch in cleaned:
        if ch == "\n":
            line += 1
        elif ch in pairs:
            stack.append((ch, line))
        elif ch in closing:
            if not stack or stack[-1][0] != closing[ch]:
                errors.append(f"{path.relative_to(ROOT)}:{line}: unmatched '{ch}'")
            else:
                stack.pop()
    for opener, ln in stack:
        errors.append(f"{path.relative_to(ROOT)}:{ln}: unclosed '{opener}'")

    # Check preprocessor #if/#ifdef/#ifndef vs #endif balance
    pp_depth = 0
    for idx, text_line in enumerate(cleaned.splitlines(), start=1):
        stripped = text_line.lstrip()
        if re.match(r"^#\s*(if|ifdef|ifndef)\b", stripped):
            pp_depth += 1
        elif re.match(r"^#\s*endif\b", stripped):
            pp_depth -= 1
            if pp_depth < 0:
                errors.append(f"{path.relative_to(ROOT)}:{idx}: extra #endif")
                pp_depth = 0
    if pp_depth != 0:
        errors.append(f"{path.relative_to(ROOT)}: unclosed #if/#ifdef/#ifndef (depth={pp_depth})")

    # Check for removed Arduino-ESP32 v3 APIs in active sketches
    if "PhantomFox.MkI" not in str(path):
        for bad_api in ("hallRead(", "ledcSetup(", "ledcAttachPin("):
            if bad_api in cleaned:
                errors.append(f"{path.relative_to(ROOT)}: uses v2-only API '{bad_api}'")

    return errors


def check_python_file(path: Path) -> list[str]:
    errors = []
    src = path.read_text(encoding="utf-8")
    try:
        tree = ast.parse(src, filename=str(path))
    except SyntaxError as exc:
        return [f"{path.relative_to(ROOT)}:{exc.lineno}: Python syntax error: {exc.msg}"]

    is_micropython = "tools" not in path.parts
    if is_micropython:
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                for alias in node.names:
                    top = alias.name.split(".")[0]
                    if top in FORBIDDEN_MP_IMPORTS:
                        errors.append(f"{path.relative_to(ROOT)}:{node.lineno}: CPython-only import '{top}'")
            elif isinstance(node, ast.ImportFrom) and node.module:
                top = node.module.split(".")[0]
                if top in FORBIDDEN_MP_IMPORTS:
                    errors.append(f"{path.relative_to(ROOT)}:{node.lineno}: CPython-only import '{top}'")
    return errors


def check_markdown_links(path: Path) -> list[str]:
    errors = []
    text = path.read_text(encoding="utf-8", errors="replace")
    # Remove fenced code blocks so sample snippets aren't checked as links
    text = re.sub(r"```.*?```", "", text, flags=re.DOTALL)
    for m in re.finditer(r"\[[^\]]*\]\(([^)]+)\)", text):
        target = m.group(1).strip()
        if not target or target.startswith(("#", "http://", "https://", "mailto:")):
            continue
        target_no_frag = unquote(target.split("#", 1)[0])
        if not target_no_frag:
            continue
        resolved = (path.parent / target_no_frag).resolve()
        if not resolved.exists():
            errors.append(f"{path.relative_to(ROOT)}: broken link -> '{target}'")
    return errors


def check_all() -> int:
    errors: list[str] = []

    # 1. Sync drift check
    for dst in HEADER_TARGETS:
        if not dst.exists() or dst.read_bytes() != HEADER_SRC.read_bytes():
            errors.append(f"Sync drift: {dst.relative_to(ROOT)} differs from common/esp32_board_config.h")
    for target_dir in MP_TARGETS:
        for name in MP_FILES:
            src = MP_SRC_DIR / name
            dst = target_dir / name
            if not dst.exists() or dst.read_bytes() != src.read_bytes():
                errors.append(f"Sync drift: {dst.relative_to(ROOT)} differs from common/micropython/{name}")

    # 2. C++ / Arduino files
    cpp_files = sorted(list(ROOT.rglob("*.ino")) + list(ROOT.rglob("*.h")))
    for f in cpp_files:
        if ".git" in f.parts:
            continue
        errors.extend(check_cpp_file(f))

    # 3. Python / MicroPython files
    py_files = sorted(ROOT.rglob("*.py"))
    for f in py_files:
        if ".git" in f.parts:
            continue
        errors.extend(check_python_file(f))

    # 4. JSON files
    json_files = sorted(ROOT.rglob("*.json"))
    for f in json_files:
        if ".git" in f.parts:
            continue
        try:
            json.loads(f.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            errors.append(f"{f.relative_to(ROOT)}:{exc.lineno}: invalid JSON: {exc.msg}")

    # 5. Markdown internal links
    md_files = sorted(ROOT.rglob("*.md"))
    for f in md_files:
        if ".git" in f.parts:
            continue
        errors.extend(check_markdown_links(f))

    print(
        f"[CHECK] Scanned {len(cpp_files)} C++/INO, {len(py_files)} Python, "
        f"{len(json_files)} JSON, {len(md_files)} Markdown file(s)."
    )
    if errors:
        print(f"[FAIL] {len(errors)} issue(s) found:")
        for e in errors:
            print("  -", e)
        return 1
    print("[PASS] All sync, syntax, AST, JSON, and link checks passed!")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Sync shared headers and validate repository.")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--sync", action="store_true", help="Copy canonical headers into sketch folders")
    group.add_argument("--check", action="store_true", help="Run all repository checks")
    args = parser.parse_args()
    return sync_files() if args.sync else check_all()


if __name__ == "__main__":
    sys.exit(main())
