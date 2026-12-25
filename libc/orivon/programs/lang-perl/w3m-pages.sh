# Run in www/ by w3m.sh, under the shell of either side: the pages as text, then over HTTP from a server of its own.
for f in *.html; do echo "== $f"; "$W3M" -dump -cols 80 "$f"; echo "exit $?"; done
echo '== stdin'; echo '<h1>Title</h1><ul><li>one<li><b>two</b></ul>' | "$W3M" -dump -T text/html -cols 40
$HTTPD -f -p 127.0.0.1:8765 -h . & server=$!
sleep 1
echo '== http'; "$W3M" -dump -cols 80 http://127.0.0.1:8765/page.html
echo '== http source'; "$W3M" -dump_source http://127.0.0.1:8765/page.html
echo '== head'; "$W3M" -dump_head http://127.0.0.1:8765/page.html | head -n 1
echo '== missing'; "$W3M" -dump http://127.0.0.1:8765/nothing; echo "exit $?"
kill $server
