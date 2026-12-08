"""Publish all three SDK archives and their SHA-256 checksums to a tagged GitHub Release."""

import argparse
import hashlib
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]


def main():
    """Check the canonical numeric tag, hash the archives and invoke gh or print the dry run.

    Return nothing on success and exit with an error for invalid inputs or publication failures.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", help="Existing GitHub tag, for example v0.2.0")
    parser.add_argument("--directory", type=Path, default=ROOT / "build/release")
    parser.add_argument("--repo", help="GitHub OWNER/REPO (defaults to the checkout's repository)")
    parser.add_argument("--dry-run", action="store_true", help="Print SHA256SUMS.txt and exit")
    args = parser.parse_args()
    if not re.fullmatch(r"v(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", args.tag):
        parser.error("Expected a release tag in vX.Y.Z format without leading zeros.")

    prefix = f"tactikui-{args.tag[1:]}-"
    suffixes = ("linux-x86_64.tar.gz", "windows-x86.zip", "windows-x64.zip")
    archives = [(args.directory / (prefix + suffix)).resolve() for suffix in suffixes]
    checksums = []
    for archive in archives:
        if not archive.is_file() or archive.stat().st_size == 0:
            parser.error(f"Missing or empty SDK archive: {archive}")
        digest = hashlib.sha256()
        with archive.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(block)
        checksums.append(f"{digest.hexdigest()}  {archive.name}\n")

    contents = "".join(checksums)
    if args.dry_run:
        print(contents, end="")
        return

    with TemporaryDirectory() as temp:
        manifest = Path(temp) / "SHA256SUMS.txt"
        manifest.write_bytes(contents.encode("ascii"))
        command = ["gh", "release", "create", args.tag, "--verify-tag", "--generate-notes"]
        if args.repo:
            command.extend(["--repo", args.repo])
        try:
            subprocess.run([*command, *archives, manifest], cwd=ROOT, check=True)
        except FileNotFoundError:
            parser.exit(1, "Install GitHub CLI (gh) to publish the prepared archives.\n")
        except subprocess.CalledProcessError as error:
            raise SystemExit(error.returncode) from error


if __name__ == "__main__":
    main()
