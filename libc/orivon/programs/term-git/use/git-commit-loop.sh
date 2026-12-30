export GIT_AUTHOR_NAME=a GIT_AUTHOR_EMAIL=a@x GIT_COMMITTER_NAME=c GIT_COMMITTER_EMAIL=c@x GIT_CONFIG_NOSYSTEM=1 HOME=/tmp
cd /tmp/k || exit 9
rm -f .git/index.lock .git/HEAD.lock .git/refs/heads/*.lock
i=0; while [ $i -lt 1000 ]; do n=0; while [ $n -lt 8 ]; do echo "$1 $i $n" > f$n; n=$((n+1)); done; git add -A && git commit -qm "$1-$i" || echo FAIL $i; echo done $i; i=$((i+1)); done
