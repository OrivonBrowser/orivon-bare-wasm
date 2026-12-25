#!/bin/bash
# link-sources.sh <src>: makes every add-on of deps.json the folder of <src> wherever the one node_modules is looked at, so that no published copy of
# one is bundled or linked beside the patched source. npm links most workspaces by itself, not all.
set -euo pipefail
src=$1
for name in $(node -p "Object.keys(require('$src/../deps.json').addons).join(' ')"); do
  rm -rf "$src"/*/node_modules/"$name" "$src"/node_modules/*/node_modules/"$name" "${src:?}/node_modules/$name"
  ln -s "../$name" "$src/node_modules/$name"
done
