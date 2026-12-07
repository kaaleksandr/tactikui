"""Audit one or more PE executables for the Windows7 or Crt dependency profile."""

import argparse
from pathlib import Path

from pe_audit import audit
from windows_build import architecture


def main():
    """Print an audit summary per executable and exit unsuccessfully on the first invalid image."""
    parser = argparse.ArgumentParser(description=__doc__)
    architecture(parser)
    parser.add_argument("--path", "-Path", nargs="+", required=True, type=Path)
    parser.add_argument("--skip-function-check", "-SkipFunctionCheck", action="store_true")
    parser.add_argument("--dependency-profile", "-DependencyProfile", choices=("Windows7", "Crt"),
                        default="Windows7")
    args = parser.parse_args()
    for path in args.path:
        try:
            print(audit(path, args.architecture, args.dependency_profile, args.skip_function_check))
        except (ValueError, OSError) as error:
            parser.exit(1, f"{path}: {error}\n")


if __name__ == "__main__":
    main()
