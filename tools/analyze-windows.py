"""Build the Windows target and run clang-tidy on the library and examples in parallel."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess

from windows_build import ROOT, Toolchain, architecture, build_directory, configuration, script


def main():
    """Analyze unique project sources, save both streams per source, and fail if any check fails."""
    parser = argparse.ArgumentParser(description=__doc__)
    architecture(parser)
    configuration(parser)
    build_directory(parser)
    parser.add_argument("--jobs", "-Jobs", type=int, choices=range(1, 17), metavar="1..16", default=4)
    args = parser.parse_args()
    build = (ROOT / (args.build_directory or f"build/{args.architecture}")).resolve()
    script("build-windows.py", "--architecture", args.architecture, "--configuration",
           args.configuration, "--build-directory", build, "--skip-tests")
    tc = Toolchain(args.architecture)
    database = json.loads((build / "compile_commands.json").read_text(encoding="utf-8"))
    roots = (ROOT / "src", ROOT / "examples")
    sources = sorted({Path(entry["directory"]) / entry["file"] for entry in database})
    sources = [file for file in sources if file.suffix in (".c", ".cpp")
               and any(root in file.parents for root in roots)]
    if not sources:
        raise ValueError("No library or example sources found in compilation database.")
    reports = build / "static-analysis"
    reports.mkdir(exist_ok=True)

    def analyze(file):
        """Analyze a source Path with MSVC CRT aliases and return clang-tidy's exit code."""
        name = file.name
        stdout = reports / f"{name}.txt"
        stderr = reports / f"{name}.stderr.txt"
        with stdout.open("wb") as out, stderr.open("wb") as err:
            # SDL's analyzer macros use POSIX names for these two MSVC CRT functions.
            result = subprocess.run([tc.llvm / "clang-tidy.exe", "-p", build,
                                     "--extra-arg=-Dstrcasecmp=_stricmp",
                                     "--extra-arg=-Dstrncasecmp=_strnicmp", file],
                                    env=tc.env, cwd=ROOT, stdout=out, stderr=err)
        print(stdout.read_text(encoding="utf-8", errors="replace"),
              stderr.read_text(encoding="utf-8", errors="replace"),
              f"Analyzed: {file}; exit code: {result.returncode}", sep="\n")
        return result.returncode

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        failures = sum(code != 0 for code in pool.map(analyze, sources))
    if failures:
        raise RuntimeError(f"Static analysis failed for {failures} files. Reports: {reports}")
    print(f"Static analysis passed for {len(sources)} sources. Reports: {reports}")


if __name__ == "__main__":
    main()
