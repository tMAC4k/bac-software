#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""
Check maximum nesting depth of C source files.

Enforces JPL Power of 10 Rule 1 / JPL C Coding Standard (D-60411) Rule 14:
control-flow nesting shall not exceed MAX_DEPTH levels.

Usage:
    check-nesting.py [--max-depth N] file1.c [file2.c ...]

Exit code 0 if all files pass, 1 if any violation is found.
"""

import argparse
import sys

MAX_DEPTH_DEFAULT = 4


def strip_comments_and_strings(source):
    """Replace comments and string literals with spaces, preserving newlines."""
    result = []
    i = 0
    n = len(source)

    while i < n:
        # Single-line comment
        if i + 1 < n and source[i] == "/" and source[i + 1] == "/":
            while i < n and source[i] != "\n":
                result.append(" ")
                i += 1
        # Multi-line comment
        elif i + 1 < n and source[i] == "/" and source[i + 1] == "*":
            result.append(" ")
            result.append(" ")
            i += 2
            while i + 1 < n and not (source[i] == "*" and source[i + 1] == "/"):
                result.append("\n" if source[i] == "\n" else " ")
                i += 1
            if i + 1 < n:
                result.append(" ")
                result.append(" ")
                i += 2
        # String literal
        elif source[i] == '"':
            result.append(" ")
            i += 1
            while i < n and source[i] != '"':
                if source[i] == "\\" and i + 1 < n:
                    result.append(" ")
                    i += 1
                result.append("\n" if source[i] == "\n" else " ")
                i += 1
            if i < n:
                result.append(" ")
                i += 1
        # Character literal
        elif source[i] == "'":
            result.append(" ")
            i += 1
            while i < n and source[i] != "'":
                if source[i] == "\\" and i + 1 < n:
                    result.append(" ")
                    i += 1
                result.append(" ")
                i += 1
            if i < n:
                result.append(" ")
                i += 1
        else:
            result.append(source[i])
            i += 1

    return "".join(result)


def check_nesting(filepath, max_depth):
    """Check nesting depth in a single C file. Returns list of violations."""
    with open(filepath, "r", encoding="utf-8", errors="replace") as f:
        source = f.read()

    cleaned = strip_comments_and_strings(source)
    lines = cleaned.split("\n")

    violations = []
    brace_depth = 0
    func_depth = -1  # -1 = outside function

    for line_num, line in enumerate(lines, start=1):
        for ch in line:
            if ch == "{":
                brace_depth += 1
                if func_depth < 0:
                    # First brace at depth 1 = entering function body
                    func_depth = 0
                else:
                    func_depth += 1
                    if func_depth > max_depth:
                        violations.append(
                            (line_num, func_depth, max_depth)
                        )
            elif ch == "}":
                if func_depth > 0:
                    func_depth -= 1
                elif func_depth == 0:
                    func_depth = -1  # Exiting function
                brace_depth -= 1
                if brace_depth < 0:
                    brace_depth = 0

    return violations


def main():
    parser = argparse.ArgumentParser(
        description="Check C nesting depth (JPL Power of 10)"
    )
    parser.add_argument(
        "--max-depth",
        type=int,
        default=MAX_DEPTH_DEFAULT,
        help=f"Maximum allowed nesting depth (default: {MAX_DEPTH_DEFAULT})",
    )
    parser.add_argument("files", nargs="+", help="C source files to check")
    args = parser.parse_args()

    failed = False

    for filepath in args.files:
        violations = check_nesting(filepath, args.max_depth)
        if violations:
            failed = True
            # Deduplicate: report each line only once with max depth found
            seen = {}
            for line_num, depth, limit in violations:
                if line_num not in seen or depth > seen[line_num]:
                    seen[line_num] = depth
            for line_num in sorted(seen):
                print(
                    f"{filepath}:{line_num}: nesting depth {seen[line_num]} "
                    f"exceeds limit of {args.max_depth} "
                    f"[JPL D-60411 Rule 14]"
                )

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
