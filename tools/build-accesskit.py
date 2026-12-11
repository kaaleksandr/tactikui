"""Building shared AccessKit adapters with LabeledBy and Windows 7 support."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import urllib.request


def build(source, directory, target, windows):
    """@brief Build the static adapter with the shared tree and platform patches from pinned sources.
    @param source Directory of the unzipped accesskit-c 0.13.0 checked archive.
    @param directory The build's own working directory, not the system Cargo directory.
    @param target Target triple Rust; native for regular Linux build.
    @param windows Mark the target Windows with a mandatory static CRT.
    @return Nothing on success, on error the assembly stops.
    """
    directory.mkdir(parents=True, exist_ok=True)
    project = directory / "source"
    project.mkdir(exist_ok=True)
    shutil.copytree(source / "src", project / "src", dirs_exist_ok=True)
    manifest = (source / "Cargo.toml").read_text(encoding="utf-8") + "\n[patch.crates-io]\n"
    lock = (source / "Cargo.lock").read_text(encoding="utf-8")
    patches = Path(__file__).resolve().parents[1] / "third_party" / "accesskit"
    crates = ["accesskit_consumer"]
    crates.extend(["accesskit_windows"] if windows else ["accesskit_unix", "accesskit_atspi_common"])
    for crate in crates:
        # Cargo.lock sets both the version and the hash of each archive. Only the copy in build is changed.
        match = re.search(r'name = "' + crate + r'"\nversion = "([^"]+)"\n'
                          r'(source = "[^"]+"\nchecksum = "([0-9a-f]{64})"\n)', lock)
        if not match:
            raise RuntimeError(f"Missing pinned package {crate}")
        version, metadata, checksum = match.groups()
        name = f"{crate}-{version}"
        archive = directory / (name + ".crate")
        if not archive.exists():
            urllib.request.urlretrieve(f"https://static.crates.io/crates/{crate}/{name}.crate",
                                       archive)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != checksum:
            raise RuntimeError(f"Checksum for {archive} does not match Cargo.lock")
        subprocess.run(["cmake", "-E", "tar", "xf", str(archive)], cwd=directory, check=True)
        env = dict(os.environ, GIT_CEILING_DIRECTORIES=str(directory))
        subprocess.run(["git", "apply", "--no-index", "--ignore-space-change",
                        str(patches / (crate + ".patch"))], cwd=directory / name, env=env, check=True)
        manifest += f'{crate} = {{ path = "../{name}" }}\n'
        lock = lock[:match.start(2)] + lock[match.end(2):]
    (project / "Cargo.toml").write_text(manifest, encoding="utf-8")
    (project / "Cargo.lock").write_text(lock, encoding="utf-8")
    env = os.environ.copy()
    # Do not switch the user toolchain. The directory for rustup belongs to the build.
    env.setdefault("RUSTUP_HOME", str(directory / "rustup"))
    env.setdefault("CARGO_HOME", str(directory / "cargo"))
    install = ["rustup", "toolchain", "install", "1.77.2", "--profile", "minimal", "--no-self-update"]
    command = ["rustup", "run", "1.77.2", "cargo", "build", "--locked", "--release",
               "--target-dir", str(directory), "--manifest-path", str(project / "Cargo.toml")]
    if target != "native":
        install.extend(["--target", target])
        command.extend(["--target", target])
    if windows:
        env["RUSTFLAGS"] = "-C target-feature=+crt-static"
    installed = subprocess.run(["rustup", "target", "list", "--installed", "--toolchain", "1.77.2"],
                               env=env, capture_output=True, text=True, check=False)
    if installed.returncode or (target != "native" and target not in installed.stdout.splitlines()):
        subprocess.run(install, env=env, check=True)
    subprocess.run(command, env=env, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("directory", type=Path)
    parser.add_argument("target")
    parser.add_argument("--windows", action="store_true")
    args = parser.parse_args()
    build(args.source.resolve(), args.directory.resolve(), args.target, args.windows)
