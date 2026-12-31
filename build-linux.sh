#!/usr/bin/env bash

set -euo pipefail

root_directory="$(
    cd \
        "$(dirname "${BASH_SOURCE[0]}")" \
        && pwd
)"

build_directory="$root_directory/build-linux"

cmake \
    -S "$root_directory" \
    -B "$build_directory" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug

cmake \
    --build "$build_directory"

echo
echo "Build completed."
echo "Controller:"
echo "$build_directory/controller/vrpc-controller"