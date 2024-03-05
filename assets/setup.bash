#!/usr/bin/env bash
set -ex

self_dir=$(cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd)
export PATH="$self_dir/bin:$PATH"
export LD_LIBRARY_PATH="$self_dir/lib:$LD_LIBRARY_PATH"
export CMAKE_PREFIX_PATH="$self_dir:$CMAKE_PREFIX_PATH"

