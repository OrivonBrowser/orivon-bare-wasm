#!/bin/sh
# libffi-config.sh <suite source> <folder>: the fficonfig.h libffi's test programs include, which its own configure would write.
mkdir -p "$2" && : > "$2/fficonfig.h"
