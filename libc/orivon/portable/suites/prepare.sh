#!/bin/bash
# prepare.sh <fetched source> <build folder>: lays the programs of this folder beside a fetched library, in <source>/orivon/.
set -eu
mkdir -p "$1/orivon" "$2"
cp "$(dirname "$0")"/programs/* "$1/orivon/"
