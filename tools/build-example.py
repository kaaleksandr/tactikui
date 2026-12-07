"""Configure and build one example using its own CMake project and platform toolchain."""

import os
from pathlib import Path
import subprocess
import sys

from windows_build import ROOT, Toolchain, text_prefix


def main():
    """Build the example directory in argv[1], forwarding remaining CMake configure arguments.

    Return nothing on success. A failed configure or build propagates its exit status.
    """
    source = Path(sys.argv[1]).resolve()
    configure_args = sys.argv[2:]
    platform = "x86" if os.name == "nt" else "linux"
    build = ROOT / "build" / "examples" / platform / source.name
    environment = None
    cmake = "cmake"
    options = ["-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"]
    if os.name == "nt":
        toolchain = Toolchain("x86")
        environment = toolchain.env
        cmake = toolchain.cmake
        options = toolchain.arguments("Release") + ["-DTACTIK_REQUIRE_X86=ON"]
        if not any(arg.startswith(("-DTACTIK_TEXT_PREFIX=", "-DTACTIK_TEXT_PREFIX:"))
                   for arg in configure_args):
            options.append(f"-DTACTIK_TEXT_PREFIX={text_prefix('x86', 'Release')}")

    subprocess.run([cmake, "-S", source, "-B", build, *options, *configure_args],
                   env=environment, check=True)
    subprocess.run([cmake, "--build", build, "--target", "application"],
                   env=environment, check=True)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
