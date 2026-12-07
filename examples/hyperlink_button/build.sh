#!/bin/sh
# Configure and build this application from any working directory.
set -eu
example_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$example_dir/../../tools/build-example.py" "$example_dir" "$@"
