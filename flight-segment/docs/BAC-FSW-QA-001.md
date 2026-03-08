# Code Quality and Static Analysis Guide

**Document ID:** BAC-FSW-QA-001
**Version:** 0.1.0 (Draft)
**Date:** 2026-03-01
**Status:** Draft
**License:** CC BY-SA 4.0

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Coding Standards](#2-coding-standards)
3. [Static Analysis Tools](#3-static-analysis-tools)
4. [Pre-commit Hooks](#4-pre-commit-hooks)
5. [Compiler Warnings](#5-compiler-warnings)
6. [Installation](#6-installation)
7. [Usage](#7-usage)
8. [Configuration Files](#8-configuration-files)
9. [CI Integration](#9-ci-integration)
- [Appendix A — Tool Version Matrix](#appendix-a--tool-version-matrix)
- [Appendix B — Suppressed Checks](#appendix-b--suppressed-checks)
- [Appendix C — Reference Documents](#appendix-c--reference-documents)
- [Appendix D — Revision History](#appendix-d--revision-history)

---

## 1. Introduction

### 1.1 Purpose

This document defines the code quality standards, static analysis toolchain, and automated verification hooks used in the BAC flight software. It serves as the reference for contributors to set up their development environment and understand the quality gates that all code must pass before merge.

### 1.2 Scope

This guide covers:

- Coding standards adopted by the project (MISRA-C, CERT-C, JPL Power of 10)
- Static analysis tools and their configuration
- Automated pre-commit and pre-push hooks
- Compiler warning flags
- Installation procedures for all required tools

### 1.3 Applicability

All C source code under `flight-segment/app/` and `flight-segment/boards/` must pass the checks defined in this document. Third-party code (Zephyr, libcsp, modules) is excluded from analysis.

### 1.4 Reference Documents

| ID | Document | Source |
|----|----------|--------|
| RD-1 | BAC-FSW-SDD-001 — Flight Software Architecture | BAC Project |
| RD-2 | MISRA C:2012 — Guidelines for the use of the C language in critical systems | MISRA |
| RD-3 | SEI CERT C Coding Standard | Carnegie Mellon SEI |
| RD-4 | JPL Institutional Coding Standard for the C Programming Language (DOCID D-60411) | NASA/JPL |
| RD-5 | Zephyr Coding Guidelines — MISRA-C subset | Zephyr Project |
| RD-6 | NASA NPR 7150.2 — Software Engineering Requirements | NASA |
| RD-7 | ECSS-E-ST-40C Rev.1 — Space Engineering: Software | ECSS |

---

## 2. Coding Standards

The BAC project adopts three complementary coding standards, prioritized by enforcement level.

### 2.1 MISRA-C:2012 — Safety-Critical C Rules

**What:** 224 guidelines (rules + directives) for writing safe, portable, and reliable C code. Originally developed for the automotive industry, now the de facto standard across aerospace, medical, and space applications.

**Why:** The Zephyr RTOS project has adopted 147 MISRA-C:2012 rules as its coding baseline. Aligning BAC application code with this subset ensures consistency with the underlying RTOS and establishes a foundation for future safety certification.

**Enforcement:** cppcheck with the MISRA addon (`--addon=misra`). The addon performs automated checking of a significant subset of MISRA rules. Full MISRA compliance requires the rule text document (~15 GBP from misra.org.uk).

**Key rules enforced:**

| Rule | Category | Description |
|------|----------|-------------|
| 8.4 | Required | Compatible declaration shall be visible when defining a function |
| 10.4 | Required | Both operands of an operator shall have the same essential type category |
| 11.3 | Required | A cast shall not be performed between a pointer to object type and a different pointer to object type |
| 14.4 | Required | The controlling expression of an if/while shall have essentially Boolean type |
| 17.7 | Required | The value returned by a function having non-void return type shall be used |
| 20.7 | Required | Expressions resulting from macro expansion shall be enclosed in parentheses |
| 21.3 | Required | The memory allocation and deallocation functions of `<stdlib.h>` shall not be used |

### 2.2 JPL Power of 10 — Design Rules for Safety-Critical Code

**What:** 10 rules created by Gerard J. Holzmann at NASA/JPL's Laboratory for Reliable Software. Designed to be simple, memorable, and verifiable by static analysis.

**Why:** These rules complement MISRA-C with higher-level design constraints. They are particularly relevant to flight software where deterministic behavior and analyzability are paramount.

**Enforcement:** Code review checklist + compiler flags + `__ASSERT` macros.

**The 10 Rules:**

| # | Rule | BAC Enforcement |
|---|------|-----------------|
| 1 | No `goto`, `setjmp`/`longjmp`, or recursion | cppcheck + code review |
| 2 | All loops must have a fixed upper bound | Code review |
| 3 | No dynamic memory allocation after initialization | MISRA Rule 21.3 (cppcheck) |
| 4 | No function longer than ~60 lines (one printed page) | Code review |
| 5 | Minimum 2 assertions per function on average | Zephyr `__ASSERT` macros |
| 6 | Declare data objects at the smallest possible scope | cppcheck `variableScope` (advisory) |
| 7 | Check return values of non-void functions; validate parameters | `-Wunused-result`, MISRA 17.7 |
| 8 | Limit preprocessor use to file inclusions and simple macros | Code review |
| 9 | Restrict pointer use (max 1 level of dereferencing) | Code review (relaxed for Zephyr APIs) |
| 10 | Compile with all warnings enabled; use static analysis with zero warnings | `-Wall -Wextra -Werror` + cppcheck + clang-tidy |

### 2.3 CERT-C — Secure Coding Standard

**What:** 89 rules and 132 recommendations from the Software Engineering Institute (SEI) at Carnegie Mellon University. Focuses on preventing security vulnerabilities in C code.

**Why:** Flight software must be resilient against unexpected inputs from ground commands, corrupted uplink data, and radiation-induced bit flips. CERT-C rules for integer overflow, buffer overflow, and concurrency safety directly address these concerns.

**Enforcement:** clang-tidy with `cert-*` checks enabled.

**Key checks enforced:**

| Check ID | Description |
|----------|-------------|
| `cert-dcl30-c` | Declare objects with appropriate storage durations |
| `cert-err34-c` | Detect errors from conversion functions (atoi, strtol) |
| `cert-exp46-c` | Do not use a bitwise operator with a Boolean-like operand |
| `cert-flp30-c` | Do not use floating-point variables as loop counters |
| `cert-int09-c` | Ensure enumeration constants map to unique values |
| `cert-msc30-c` | Do not use the `rand()` function |
| `cert-str34-c` | Cast characters to unsigned char before converting to larger integer sizes |

### 2.4 Deviations from Strict Compliance

Several Zephyr RTOS patterns deviate from strict MISRA-C and JPL Power of 10 rules. These are accepted project deviations:

| Deviation | Affected Standard | Justification |
|-----------|-------------------|---------------|
| Zephyr macro-heavy APIs (`DEVICE_DT_DEFINE`, `LOG_MODULE_REGISTER`, `K_THREAD_STACK_DEFINE`) | MISRA Dir 4.9 | Fundamental to Zephyr's design; cannot be replaced with inline functions |
| Function-like macros with side effects (`LOG_ERR`, `LOG_DBG`) | MISRA Rule 20.7 | Standard Zephyr logging API |
| Pointer arithmetic in device driver APIs | MISRA Rule 18.4 | Required by Zephyr driver model |
| Multi-level pointer dereferencing (callback chains, linked lists) | JPL Rule 9 | Required by CSP and Zephyr APIs |
| `ARG_UNUSED()` macro for unused callback parameters | MISRA Rule 2.7 | Zephyr convention for callback signatures |

**Policy:** Strict rules apply to BAC application code (`app/src/`). Zephyr API usage patterns are accepted as documented deviations. Each deviation should be justified and traceable to a Zephyr or libcsp API requirement.

---

## 3. Static Analysis Tools

### 3.1 Overview

The BAC project uses a layered static analysis approach:

```
Layer 1 — Compiler (every build)
  GCC warnings: -Wall -Wextra -Werror + targeted flags

Layer 2 — Pre-commit (every commit)
  clang-format: code formatting
  cppcheck:     bug detection, style, MISRA-C

Layer 3 — Manual / CI (planned)
  clang-tidy:   CERT-C, bugprone, clang static analyzer
  west build:   compilation check (all test modes)

Layer 4 — CI (future, on every PR)
  CodeChecker:  orchestrates cppcheck + clang-tidy + clangsa
  GCC -fanalyzer: interprocedural path-sensitive analysis
  Coverity Scan: deep analysis (free for open-source)
```

### 3.2 cppcheck

**Purpose:** General-purpose C/C++ static analyzer. Detects null pointer dereferences, out-of-bounds access, uninitialized variables, dead code, and MISRA-C violations.

**License:** GPL (open-source)

**Version:** 2.17+

**Integration:** Runs automatically on every `git commit` via pre-commit hook. Analyzes only BAC application code (`flight-segment/app/` and `flight-segment/boards/`).

**Checks enabled:**

| Category | Flag | What it catches |
|----------|------|-----------------|
| Warning | `--enable=warning` | Potential bugs and undefined behavior |
| Style | `--enable=style` | Code style issues, unused variables |
| Performance | `--enable=performance` | Suboptimal code patterns |
| Portability | `--enable=portability` | Platform-dependent code |

**MISRA-C addon:** When the MISRA rule text file is available, cppcheck can perform automated MISRA-C:2012 checking:

```bash
# Create misra.json pointing to your rule text
echo '{"script": "misra.py", "args": ["--rule-texts=/path/to/misra_rules.txt"]}' > misra.json

# Run with MISRA addon
cppcheck --addon=misra.json --error-exitcode=1 flight-segment/app/src/
```

### 3.3 clang-tidy

**Purpose:** Linter framework built on LLVM/Clang. Provides CERT-C secure coding checks, bugprone pattern detection, and the Clang Static Analyzer (path-sensitive analysis).

**License:** Apache 2.0 (open-source)

**Version:** 18+

**Integration:** Runs manually or via future CI. Requires `compile_commands.json` generated by a west build (see Section 7.3).

**Check categories enabled:**

| Category | Prefix | What it catches |
|----------|--------|-----------------|
| Bugprone | `bugprone-*` | Common bug patterns (use-after-move, integer overflow, dangling references) |
| CERT-C | `cert-*` | SEI CERT C Coding Standard rules (security-focused) |
| Clang Analyzer | `clang-analyzer-*` | Path-sensitive analysis (null deref, memory leaks, logic errors) |
| Performance | `performance-*` | Unnecessary copies, inefficient operations |

### 3.4 clang-format

**Purpose:** Automatic code formatter. Enforces the Zephyr/Linux kernel coding style.

**License:** Apache 2.0 (open-source)

**Version:** 18+

**Integration:** Runs on every `git commit` via pre-commit hook. Automatically reformats staged C/H files.

**Style:** Tabs, 8-space indent width, 100-character line limit, Linux (K&R) brace style. Configuration is defined in `.clang-format` at the repository root, copied from Zephyr v3.7.1.

### 3.5 GCC Compiler Warnings

**Purpose:** First line of defense. Compiler warnings catch type errors, format string bugs, shadowed variables, and implicit conversions at compile time with zero overhead.

**Integration:** Always active. Configured in `flight-segment/app/CMakeLists.txt`. All warnings are treated as errors (`-Werror`).

See Section 5 for the full list of warning flags.

---

## 4. Pre-commit Hooks

### 4.1 Hook Architecture

The project uses the [pre-commit framework](https://pre-commit.com/) (v3.5.0+) to manage Git hooks. Two hook stages are configured:

**Pre-commit stage** (runs on `git commit`):

| Hook | Source | Action |
|------|--------|--------|
| `trailing-whitespace` | pre-commit-hooks | Removes trailing whitespace |
| `end-of-file-fixer` | pre-commit-hooks | Ensures files end with a newline |
| `check-yaml` | pre-commit-hooks | Validates YAML syntax |
| `check-merge-conflict` | pre-commit-hooks | Detects merge conflict markers |
| `check-added-large-files` | pre-commit-hooks | Blocks files > 256 KB |
| `clang-format` | mirrors-clang-format | Formats C/H files to Zephyr style |
| `cppcheck` | local | Static analysis (warning, style, performance, portability) |
| `check-nesting` | local | Nesting depth ≤ 4 levels (JPL D-60411 Rule 14) |

**Manual / CI checks** (not yet automated as hooks):

| Check | Tool | Action |
|-------|------|--------|
| Build verification | `west build` | Compile all test modes to verify no regressions |
| CERT-C analysis | `clang-tidy` | CERT-C + bugprone + clang static analyzer |

> **Note:** These checks require a full Zephyr build environment with
> `compile_commands.json`. They are suited for CI pipelines or manual
> pre-push verification, not local hooks (see Section 7.3 and Section 9).

### 4.2 Hook Behavior

- **Pre-commit hooks** run fast (< 10 seconds) and act on staged files only.
- **clang-format** automatically fixes formatting in-place. If it modifies a file, the commit is aborted so you can review and re-stage the changes.
- **cppcheck** exits with error code 1 if any warning, style, performance, or portability issue is found. The commit is blocked until the issue is resolved.
- **check-nesting** enforces a maximum nesting depth of 4 levels per function, per JPL C Coding Standard D-60411 Rule 14. Uses `scripts/check-nesting.py` (Python 3, no external dependencies). Reduce nesting with early returns, guard clauses, or function extraction.
- **clang-tidy** requires a `compile_commands.json` file from a previous west build. Run it manually before pushing (see Section 7.3).

### 4.3 Bypassing Hooks

In exceptional cases, hooks can be bypassed:

```bash
# Skip pre-commit hooks (use sparingly — document the reason in the commit message)
git commit --no-verify -m "WIP: reason for skipping hooks"

# Skip pre-push hooks
git push --no-verify
```

**Policy:** `--no-verify` should only be used for work-in-progress commits on feature branches, never on `main`. All code merged to `main` must pass all hooks.

---

## 5. Compiler Warnings

The following GCC flags are set in `flight-segment/app/CMakeLists.txt`:

| Flag | Standard | Purpose |
|------|----------|---------|
| `-Wall` | Baseline | Enable most common warnings |
| `-Wextra` | Baseline | Enable additional warnings not covered by `-Wall` |
| `-Werror` | JPL Rule 10 | Treat all warnings as errors — no code ships with warnings |
| `-Wshadow` | MISRA-C | Detect variable shadowing (inner scope hides outer variable) |
| `-Wdouble-promotion` | MISRA-C | Detect implicit `float` → `double` promotion (wastes cycles on Cortex-M4) |
| `-Wformat=2` | CERT-C | Strict format string checking for `printf`/`scanf` family |
| `-Wformat-truncation` | CERT-C | Detect `snprintf` output truncation |
| `-Wundef` | MISRA-C | Warn on undefined macro in `#if` expressions |
| `-Wconversion` | MISRA-C | Detect implicit type conversions that may change value |
| `-Wno-error=conversion` | — | Downgrade conversion warnings to non-fatal — Zephyr headers trigger false positives |
| `-Wno-error=sign-conversion` | — | Downgrade sign-conversion warnings to non-fatal — same reason |
| `-Wno-unused-parameter` | — | Suppress unused parameter warnings (Zephyr callbacks have mandatory signatures) |
| `-fno-common` | MISRA-C | Reject tentative definitions — catch duplicate global variables |
| `-fstack-usage` | Safety | Generate `.su` files reporting stack usage per function |

### 5.1 Stack Usage Analysis

The `-fstack-usage` flag generates `.su` files during compilation. These files report the stack usage of each function, enabling verification that thread stacks are adequately sized.

Example `.su` file output:

```
heartbeat.c:27:13:hb_tx_task	128	static
heartbeat.c:73:13:hb_rx_task	96	static
```

Stack usage values marked `static` are exact. Values marked `dynamic` or `bounded` contain variable-length arrays or alloca and require additional analysis.

---

## 6. Installation

### 6.1 Prerequisites

| Tool | Minimum Version | Purpose | Required |
|------|-----------------|---------|----------|
| Python | 3.8+ | Required by pre-commit | Yes |
| pip | 21+ | Python package manager | Yes |
| pre-commit | 3.5.0+ | Git hook framework | Yes |
| cppcheck | 2.10+ | Static analysis (MISRA-C) | Yes |
| clang-tidy | 18+ | Static analysis (CERT-C, bugprone) | Yes |
| clang-format | 18+ | Code formatting | Yes |
| west | 1.3+ | Zephyr build tool | Yes (for pre-push hooks) |
| Zephyr SDK | 0.16.8+ | ARM toolchain | Yes (for pre-push hooks) |

### 6.2 Quick Install

```bash
# 1. Install pre-commit framework (Python package)
pip install --user pre-commit

# 2. Install native static analysis tools
#    Debian/Ubuntu: sudo apt install cppcheck clang-tidy clang-format
#    macOS:         brew install cppcheck llvm
#    Arch:          sudo pacman -S cppcheck clang

# 3. Install git hooks
cd bac-software/
./scripts/setup-hooks.sh
```

### 6.3 Platform-Specific Install

**Ubuntu / Debian (WSL2):**

```bash
# System packages (alternative to pip)
sudo apt-get install -y cppcheck clang-tidy clang-format

# Pre-commit (always via pip)
pip install --user pre-commit

# Install hooks
./scripts/setup-hooks.sh
```

**macOS (Homebrew):**

```bash
brew install cppcheck llvm pre-commit

# llvm provides both clang-tidy and clang-format
# Add to PATH if needed:
export PATH="/opt/homebrew/opt/llvm/bin:$PATH"

# Install hooks
./scripts/setup-hooks.sh
```

**Arch Linux:**

```bash
sudo pacman -S cppcheck clang python-pre-commit

# Install hooks
./scripts/setup-hooks.sh
```

### 6.4 Verify Installation

```bash
# Check all tools
pre-commit --version     # Expected: pre-commit 3.5.0+
cppcheck --version       # Expected: Cppcheck 2.10+
clang-tidy --version     # Expected: LLVM 18+
clang-format --version   # Expected: clang-format 18+

# Check hooks are installed
ls -la .git/hooks/pre-commit .git/hooks/pre-push

# Run all hooks manually
pre-commit run --all-files
```

---

## 7. Usage

### 7.1 Normal Workflow

After installation, hooks run automatically:

```bash
# Edit code
vim flight-segment/app/src/services/heartbeat.c

# Stage and commit — hooks run automatically
git add flight-segment/app/src/services/heartbeat.c
git commit -m "Fix heartbeat timeout calculation"

# Output:
# trim trailing whitespace...............Passed
# fix end of files.......................Passed
# check yaml............................Passed
# check for merge conflicts..............Passed
# check for added large files...........Passed
# clang-format...........................Passed
# cppcheck (static analysis)............Passed
```

If any hook fails, the commit is aborted. Fix the issue and try again.

### 7.2 Running Hooks Manually

```bash
# Run all pre-commit hooks on all files
pre-commit run --all-files

# Run a specific hook
pre-commit run cppcheck --all-files
pre-commit run clang-format --all-files

# Run on specific files
pre-commit run cppcheck --files flight-segment/app/src/services/heartbeat.c
```

### 7.3 Generating compile_commands.json for clang-tidy

clang-tidy requires a compilation database to resolve include paths and macros. Generate it with:

```bash
west build -b micromod_stm32f405 flight-segment/app -- \
  -DOVERLAY_CONFIG="node_a.conf" \
  -DCONFIG_BAC_TEST_T1=y \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

# The file is generated at:
# flight-segment/build/compile_commands.json
```

After generating, clang-tidy will work in pre-push hooks and manual runs.

### 7.4 Running cppcheck with MISRA Addon

To enable MISRA-C:2012 checking, you need the MISRA rule text (available from misra.org.uk for ~15 GBP):

```bash
# Create addon configuration
cat > misra.json << 'EOF'
{
  "script": "misra.py",
  "args": ["--rule-texts=/path/to/misra_2012_rules.txt"]
}
EOF

# Run cppcheck with MISRA addon
cppcheck --addon=misra.json --error-exitcode=1 \
  --suppress=missingIncludeSystem \
  flight-segment/app/src/
```

### 7.5 Running Zephyr SCA Integration

Zephyr provides native static code analysis integration via the `ZEPHYR_SCA_VARIANT` build variable:

```bash
# cppcheck via Zephyr build system
west build -b micromod_stm32f405 flight-segment/app -- \
  -DZEPHYR_SCA_VARIANT=cppcheck

# GCC -fanalyzer (interprocedural analysis)
west build -b micromod_stm32f405 flight-segment/app -- \
  -DZEPHYR_SCA_VARIANT=gcc

# CodeChecker (orchestrates cppcheck + clang-tidy + clangsa)
west build -b micromod_stm32f405 flight-segment/app -- \
  -DZEPHYR_SCA_VARIANT=codechecker
```

---

## 8. Configuration Files

### 8.1 File Locations

| File | Location | Purpose |
|------|----------|---------|
| `.pre-commit-config.yaml` | Repository root | Hook definitions and tool versions |
| `.clang-format` | Repository root | Code formatting rules (Zephyr style) |
| `.clang-tidy` | Repository root | clang-tidy check selection and options |
| `.editorconfig` | Repository root | Editor indent/encoding settings |
| `flight-segment/app/CMakeLists.txt` | App directory | Compiler warning flags |
| `scripts/setup-hooks.sh` | Scripts directory | One-command hook installation |

### 8.2 .clang-format

Copied from the Zephyr v3.7.1 repository. Key settings:

| Setting | Value | Notes |
|---------|-------|-------|
| `BasedOnStyle` | LLVM | Base style |
| `IndentWidth` | 8 | Linux kernel convention |
| `UseTab` | ForContinuationAndIndentation | Tabs for indent, spaces for alignment |
| `ColumnLimit` | 100 | Maximum line length |
| `BreakBeforeBraces` | Linux | K&R brace style |
| `SortIncludes` | Never | Preserve intentional include order |
| `InsertBraces` | true | Always use braces for if/for/while |

### 8.3 .clang-tidy

Check selection:

| Category | Enabled | Disabled |
|----------|---------|----------|
| `bugprone-*` | All | `easily-swappable-parameters`, `reserved-identifier` |
| `cert-*` | All | `dcl37-c`, `dcl51-cpp` (alias for reserved-identifier) |
| `clang-analyzer-*` | All | `security.insecureAPI.DeprecatedOrUnsafeBufferHandling` |
| `performance-*` | All | — |
| `readability-*` | — | All (too noisy with Zephyr macros) |

Warnings from `bugprone-*`, `cert-*`, and `clang-analyzer-*` are treated as errors (`WarningsAsErrors`).

### 8.4 .editorconfig

Per-filetype settings applied by editors that support EditorConfig:

| File Type | Indent | Size | Line Ending |
|-----------|--------|------|-------------|
| C/H | Tab | 8 | LF |
| Python | Space | 4 | LF |
| YAML | Space | 2 | LF |
| CMake | Space | 2 | LF |
| DTS | Tab | 8 | LF |
| Kconfig | Tab | 8 | LF |
| Markdown | Space | — | LF |
| Shell | Space | 4 | LF |

---

## 9. CI Integration

### 9.1 Current State

CI integration is planned but not yet implemented. The current quality gates are enforced locally via pre-commit hooks. clang-tidy and build verification are run manually before pushing (see Section 7.3).

### 9.2 Planned CI Pipeline

The following CI stages are planned for implementation on Codeberg CI or GitHub Actions:

```
Stage 1 — Build
  west build (all 6 test modes, GCC warnings as errors)

Stage 2 — Static Analysis (cppcheck)
  west build -- -DZEPHYR_SCA_VARIANT=cppcheck

Stage 3 — Static Analysis (CodeChecker)
  west build -- -DZEPHYR_SCA_VARIANT=codechecker

Stage 4 — Static Analysis (GCC -fanalyzer)
  west build -- -DZEPHYR_SCA_VARIANT=gcc

Stage 5 — Deep Analysis (periodic, not per-commit)
  Coverity Scan (free for open-source projects)
```

### 9.3 Coverity Scan

[Coverity Scan](https://scan.coverity.com/) provides free deep static analysis for open-source projects. The Zephyr project itself uses Coverity Scan. Registration requires:

1. Register the BAC project at scan.coverity.com
2. Submit periodic builds (rate-limited to a few per day)
3. Review results on the Coverity dashboard

Coverity provides path-sensitive analysis with very low false-positive rates, catching bugs that simpler tools miss (concurrency defects, resource leaks, complex null pointer paths).

---

## Appendix A — Tool Version Matrix

| Tool | Minimum | Tested | Install Method |
|------|---------|--------|----------------|
| pre-commit | 3.5.0 | 3.5.0 | `pip install --user pre-commit` |
| cppcheck | 2.10 | 2.17.1 | `apt install cppcheck` or `brew install cppcheck` |
| clang-tidy | 18 | 18.1.8 | `apt install clang-tidy` or `brew install llvm` |
| clang-format | 18 | 18.1.8 | `apt install clang-format` or `brew install llvm` |
| GCC (ARM) | 12 | Zephyr SDK 0.16.8 | Zephyr SDK |
| Python | 3.8 | 3.8.10 | System package |
| west | 1.3 | — | `pip install west` |

---

## Appendix B — Suppressed Checks

The following checks are suppressed in the default configuration. Each suppression is justified:

### cppcheck Suppressions

| Check ID | Reason |
|----------|--------|
| `missingIncludeSystem` | Zephyr system headers are not in the default include path during standalone cppcheck analysis |
| `unusedFunction` | cppcheck cannot see Zephyr build system's conditional compilation (`target_sources_ifdef`) |
| `variableScope` | Embedded C convention often declares variables at the top of function scope for clarity. MISRA Rule 8.9 (advisory) allows both approaches |
| `normalCheckLevelMaxBranches` | Informational message about analysis depth, not a code issue |

### clang-tidy Suppressions

| Check ID | Reason |
|----------|--------|
| `bugprone-easily-swappable-parameters` | Zephyr and CSP APIs have multiple parameters of the same type (e.g., `csp_connect(prio, addr, port, timeout, opts)`) — cannot be changed |
| `bugprone-reserved-identifier` | Zephyr macros use `__` prefixed identifiers (e.g., `__packed`, `__aligned`, `__syscall`) |
| `cert-dcl37-c` | Alias for `reserved-identifier` — same reason as above |
| `cert-dcl51-cpp` | Alias for `reserved-identifier` — same reason as above |
| `clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling` | `memset`/`memcpy` are standard and necessary in embedded C for packet construction and buffer operations |

---

## Appendix C — Reference Documents

| Document | URL |
|----------|-----|
| MISRA C:2012 (adopted) | https://misra.org.uk/ |
| MISRA C:2025 (future consideration) | https://misra.org.uk/ |
| SEI CERT C Coding Standard | https://wiki.sei.cmu.edu/confluence/display/c/ |
| JPL C Coding Standard (PDF) | https://yurichev.com/mirrors/C/JPL_Coding_Standard_C.pdf |
| Power of 10 Rules | https://en.wikipedia.org/wiki/The_Power_of_10:_Rules_for_Developing_Safety-Critical_Code |
| Zephyr Coding Guidelines | https://docs.zephyrproject.org/latest/contribute/coding_guidelines/index.html |
| Zephyr Static Code Analysis | https://docs.zephyrproject.org/latest/develop/sca/index.html |
| NASA NPR 7150.2 | https://nodis3.gsfc.nasa.gov/displayAll.cfm?Internal_ID=N_PR_7150_002A_ |
| ECSS-E-ST-40C Rev.1 | https://ecss.nl/standard/ecss-e-st-40c-rev-1-software-30-april-2025/ |
| pre-commit Framework | https://pre-commit.com/ |
| cppcheck | https://cppcheck.sourceforge.io/ |
| clang-tidy | https://clang.llvm.org/extra/clang-tidy/ |
| Coverity Scan (free for OSS) | https://scan.coverity.com/ |
| NASA cFS Repository | https://github.com/nasa/cFS |
| Memfault: Best GCC Flags for Embedded | https://interrupt.memfault.com/blog/best-and-worst-gcc-clang-compiler-flags |
| Memfault: Pre-commit for Firmware | https://interrupt.memfault.com/blog/pre-commit |

---

## Appendix D — Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1.0 | 2026-03-01 | BAC Contributors | Initial draft — coding standards, tool configuration, installation guide |
