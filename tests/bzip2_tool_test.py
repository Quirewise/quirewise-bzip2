#!/usr/bin/env python3
"""End-to-end checks for the bunzip2 command line tool."""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

failures = 0


def check(condition: bool, message: str) -> None:
    global failures
    if not condition:
        print(f"FAIL: {message}", file=sys.stderr)
        failures += 1


def run(tool: Path, *args: str) -> subprocess.CompletedProcess[bytes]:
    return subprocess.run([str(tool), *args], capture_output=True, check=False)


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: bzip2_tool_test.py <bunzip2> <data-dir>", file=sys.stderr)
        return 2
    tool = Path(sys.argv[1])
    data_dir = Path(sys.argv[2])

    version = run(tool, "--version")
    check(version.returncode == 0, "version exits 0")
    check(b"bunzip2" in version.stdout, "version mentions the tool name")
    check(run(tool).returncode == 2, "no arguments exit 2")

    with tempfile.TemporaryDirectory(prefix="bzip2-tool-") as temp:
        work = Path(temp)
        source = data_dir / "sample.bz2"
        expected = data_dir / "sample.txt"
        if not source.is_file() or not expected.is_file():
            check(False, "fixtures present")
        else:
            payload = expected.read_bytes()
            decoded = work / "sample.txt"
            result = run(tool, str(source), str(decoded), "--size",
                         str(len(payload)))
            check(result.returncode == 0, "decompress exits 0")
            if result.returncode == 0:
                check(decoded.read_bytes() == payload,
                      "decoded bytes match the reference")

            # Wrong size must fail, not truncate silently.
            wrong = work / "wrong.txt"
            result = run(tool, str(source), str(wrong), "--size",
                         str(len(payload) - 1))
            check(result.returncode == 4,
                  "wrong output size exits 4")

            # Missing --size is a usage error.
            check(
                run(tool, str(source), str(work / "x.txt")).returncode == 2,
                "missing --size exits 2",
            )

            bogus = work / "bogus.bz2"
            bogus.write_bytes(b"not a bzip2 stream")
            check(
                run(tool, str(bogus), str(work / "y.txt"), "--size", "16")
                .returncode == 4,
                "malformed input exits 4",
            )

    if failures:
        print(f"{failures} bzip2 tool check(s) failed", file=sys.stderr)
        return 1
    print("bzip2 tool checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
