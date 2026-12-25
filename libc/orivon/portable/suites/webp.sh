#!/bin/bash
# webp.sh <libwebp source> <build folder>: the programs, and libwebp's sample picture with its published pixels as C arrays.
set -eu
bash "$(dirname "$0")/prepare.sh" "$1" "$2"
array () { echo "static const unsigned char $1[] = {"; od -An -v -tu1 "$2" | tr -s ' ' ',' | sed 's/^,//; s/$/,/'; echo "};"; }
{ array webp "$1/examples/test.webp"; array ppm "$1/examples/test_ref.ppm"; } > "$1/orivon/picture.h"
