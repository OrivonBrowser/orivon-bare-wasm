#!/bin/sh
# skip-ipv6.sh <udx-native source copy>: for a machine whose kernel has no IPv6, where the first IPv6 test ends the whole file,
# natively too. Turns those tests, by title, into test.skip in the copy, so both sides of a comparison leave out the same ones.
set -eu
for title in 'can bind to ipv6 and close' 'simple message ipv6' 'can bind to ipv6 and receive from ipv4' 'can bind to ipv6 and send to ipv4' \
  'can bind to ipv6 only and not receive from ipv4' 'try send simple message ipv6' 'ipv6 streams' 'lookup ipv6'; do
  sed -i "s/^test('$title'/test.skip('$title'/" "$1"/test/*.js
done
echo "skipped $(cat "$1"/test/*.js | grep -c "^test.skip(") tests"
