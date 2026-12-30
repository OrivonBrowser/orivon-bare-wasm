export GIT_AUTHOR_NAME=a GIT_AUTHOR_EMAIL=a@x GIT_COMMITTER_NAME=c GIT_COMMITTER_EMAIL=c@x GIT_CONFIG_NOSYSTEM=1
D=$(mktemp -d ${TMPDIR:-/tmp}/tm.XXXXXX); export HOME=$D; cd $D && git init -q r && cd r
t () { local a=$(date +%s%N); "$@" > /dev/null; local r=$?; echo "$(( ($(date +%s%N) - a)/1000000 )) ms rc $r: $*"; }
i=0; a=$(date +%s); while [ $i -lt 2000 ]; do [ $((i % 100)) = 0 ] && { d=$((i/100)); mkdir d$d; }; echo "file $i" > d$d/f$i; i=$((i+1)); done; echo "made 2000 in $(($(date +%s)-a)) s"
t true
t git --version
t git add -A
t git status --porcelain
t git status --porcelain
t git commit -qm one
t git status --porcelain
t git log --oneline
echo x >> d0/f1; t git status --porcelain
t git diff
t git gc -q
t git fsck
