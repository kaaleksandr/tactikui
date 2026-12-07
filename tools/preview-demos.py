"""Capture the C and C++ SDL galleries' CPU-rendered frames as BMP files."""

import argparse
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from windows_build import ROOT, build_directory


def main():
    """Run both gallery smoke tests and replace each output only after a fresh capture succeeds."""
    parser = argparse.ArgumentParser(description=__doc__)
    build_directory(parser, Path("build/x86"))
    parser.add_argument("--output-directory", "-OutputDirectory", type=Path)
    args = parser.parse_args()
    build = (ROOT / args.build_directory).resolve()
    if not (build / "CTestTestfile.cmake").is_file():
        parser.error(f"Configured CTest build was not found: {build}")
    output = (ROOT / (args.output_directory or build / "previews")).resolve()
    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output) as temp:
        for language in ("c", "cpp"):
            capture = Path(temp) / f"demo_{language}.bmp"
            subprocess.run(["ctest", "--test-dir", build, "-R", f"^sdl_main_demo_{language}_smoke$",
                            "--output-on-failure", "--no-tests=error"], check=True,
                           env=dict(os.environ, TACTIK_SDL_SMOKE_CAPTURE=str(capture)))
            if not capture.is_file() or capture.stat().st_size <= 54:
                raise ValueError(f"Missing or incomplete BMP capture: {capture}")
            print(capture.replace(output / capture.name))


if __name__ == "__main__":
    main()
