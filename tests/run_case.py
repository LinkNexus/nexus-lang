#!/usr/bin/env python3
"""Run one end-to-end test case: compile with nexus, run, compare.

A case is a source file plus one sibling expectation file:

  foo.nx + foo.out   build must succeed; the program's stdout must equal
                     foo.out exactly and it must exit 0.
  foo.nx + foo.err   build must fail; every non-empty line of foo.err must
                     appear somewhere in the compiler's stderr. Use this for
                     parser and type errors, e.g. a line like
                     "foo.nx:3:9: error: unknown name 'x'".
  foo.nx + foo.panic build must succeed; the program must exit non-zero and
                     every non-empty line of foo.panic must appear in its
                     stderr, e.g. "foo.nx:3:9: runtime error: division by zero".
                     An optional foo.out is then the stdout expected before
                     the program stopped.

A .c source is compiled with `nexus cc` instead of `nexus build`; that is how
the backend toolchain is tested independently of the frontend.

With --dump lex|parse|emit, the source goes through `nexus lex`, `nexus parse`
or `nexus emit` and nothing is run: foo.out is the expected dump (compared with the command's
stdout), and foo.err lists diagnostics that must appear when the stage fails.

Usage: run_case.py --nexus <bin> --work-dir <dir> [--tcc] [--optimize]
                   [--dump lex|parse|emit] <source>
"""

import argparse
import subprocess
import sys
from pathlib import Path

TIMEOUT_SECONDS = 10


def fail(msg: str) -> int:
    print(f"FAIL: {msg}", file=sys.stderr)
    return 1


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--nexus", required=True, type=Path)
    ap.add_argument("--work-dir", required=True, type=Path)
    ap.add_argument("--tcc", action="store_true")
    ap.add_argument("--optimize", action="store_true", help="pass -O to nexus")
    ap.add_argument("--dump", choices=["lex", "parse", "emit"],
                    help="test the output of `nexus lex` / `parse` / `emit`")
    ap.add_argument("source", type=Path)
    args = ap.parse_args()

    src: Path = args.source
    out_file = src.with_suffix(".out")
    err_file = src.with_suffix(".err")
    panic_file = src.with_suffix(".panic")
    if err_file.exists() and (out_file.exists() or panic_file.exists()):
        return fail(f"{err_file.name} cannot be combined with {out_file.name} or {panic_file.name}")
    if not (out_file.exists() or err_file.exists() or panic_file.exists()):
        return fail(f"{src.name} needs {out_file.name}, {err_file.name} or {panic_file.name}")

    args.work_dir.mkdir(parents=True, exist_ok=True)
    exe = args.work_dir / (src.stem + ("-tcc" if args.tcc else "") + ("-O" if args.optimize else ""))
    # Stage dumps run inside the case's folder with the bare file name, so a
    # dump that contains the source name (the generated C does) is the same
    # on every machine.
    cwd = None
    if args.dump:
        build_cmd = [str(args.nexus.resolve()), args.dump, src.name]
        cwd = src.parent
    else:
        command = "cc" if src.suffix == ".c" else "build"
        build_cmd = [str(args.nexus), command, str(src), "-o", str(exe)]
    if args.tcc:
        build_cmd.append("--tcc")
    if args.optimize:
        build_cmd.append("-O")

    build = subprocess.run(build_cmd, capture_output=True, text=True, timeout=TIMEOUT_SECONDS, cwd=cwd)

    if err_file.exists():
        expected_lines = [line.strip() for line in err_file.read_text().splitlines() if line.strip()]
        if not expected_lines:
            return fail(f"{err_file.name} is empty: it must list at least one expected line")
        if build.returncode == 0:
            return fail("expected the build to fail, but it succeeded")
        missing = [line for line in expected_lines if line not in build.stderr]
        if missing:
            print("compiler stderr:\n" + build.stderr, file=sys.stderr)
            return fail("missing from stderr: " + "; ".join(missing))
        return 0

    if build.returncode != 0:
        print(build.stderr, file=sys.stderr)
        return fail(f"build failed (exit {build.returncode})")

    if args.dump:
        expected = out_file.read_text()
        if build.stdout != expected:
            print(f"--- expected\n{expected}--- actual\n{build.stdout}---", file=sys.stderr)
            return fail(f"{args.dump} dump differs")
        return 0

    try:
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=TIMEOUT_SECONDS)
    except subprocess.TimeoutExpired:
        return fail(f"program ran longer than {TIMEOUT_SECONDS}s")

    if out_file.exists():
        expected = out_file.read_text()
        if run.stdout != expected:
            print(f"--- expected\n{expected}--- actual\n{run.stdout}---", file=sys.stderr)
            return fail("stdout differs")

    if panic_file.exists():
        expected_lines = [line.strip() for line in panic_file.read_text().splitlines() if line.strip()]
        if not expected_lines:
            return fail(f"{panic_file.name} is empty: it must list at least one expected line")
        if run.returncode == 0:
            return fail("expected the program to fail, but it exited with 0")
        missing = [line for line in expected_lines if line not in run.stderr]
        if missing:
            print("program stderr:\n" + run.stderr, file=sys.stderr)
            return fail("missing from the program's stderr: " + "; ".join(missing))
        return 0

    if run.returncode != 0:
        print("program stderr:\n" + run.stderr, file=sys.stderr)
        return fail(f"program exited with {run.returncode}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
