# git real work, deterministic: the same lines on Linux and in a tab. $1: how many files.
N=${1:-5000}
export GIT_AUTHOR_NAME=a GIT_AUTHOR_EMAIL=a@x GIT_COMMITTER_NAME=c GIT_COMMITTER_EMAIL=c@x GIT_AUTHOR_DATE='1700000000 +0000' GIT_COMMITTER_DATE='1700000000 +0000' GIT_PAGER=cat GIT_CONFIG_NOSYSTEM=1
B=$PWD/scratch; rm -rf "$B"; mkdir -p "$B/home"; export HOME=$B/home; cd "$B" || exit 1
git config --global init.defaultBranch main; git config --global protocol.file.allow always; git config --global advice.detachedHead false
step () { echo "=== $*"; }
step init; git init -q repo; cd repo
step files; i=0; d=0; while [ $i -lt $N ]; do [ $((i % 100)) = 0 ] && { d=$((i/100)); mkdir -p d$d; }; echo "file $i" > d$d/f$i; i=$((i+1)); done; ls | wc -l
step add; git add -A; echo $?; git ls-files | wc -l
step commit; git commit -qm one; echo $?; git rev-parse HEAD
step status; git status --porcelain | wc -l; echo changed >> d0/f1; rm d0/f2; echo new > newfile; git status --porcelain
git add -A; git commit -qm two; git rev-parse HEAD
step gc; git gc -q; echo $?; git count-objects -v | grep -E '^(count|in-pack|packs|garbage):'
step fsck; git fsck --full --no-dangling 2>&1; echo $?
step rebase; for n in 1 2 3 4; do echo $n > r$n; git add r$n; git commit -qm r$n; done
GIT_SEQUENCE_EDITOR="sed -i -e 2s/^pick/squash/ -e 3s/^pick/reword/" GIT_EDITOR="sed -i -e 1s/^r/edited-r/" git rebase -i HEAD~4 2>&1; echo $?; git log --format='%h %s' -4
step bisect; for n in $(seq 1 16); do echo $n > num; git add num; git commit -qm n$n; done
git bisect start HEAD HEAD~15 2>&1 | head -3; git bisect run sh -c 'test $(cat num) -lt 11' 2>&1 | grep -E 'is the first bad|^    n'; git bisect reset 2>&1 | tail -1; git log --format=%s -1
step worktree; git worktree add -q ../wt -b side 2>&1; (cd ../wt && echo w > wfile && git add wfile && git commit -qm wt && git log --format=%s -1); git worktree list | sed "s|$B|B|" ; git merge -q side 2>&1; echo $?; ls wfile; git worktree remove ../wt; git worktree list | wc -l; git branch -d side
step submodule; git init -q ../sub; (cd ../sub && echo s > s && git add s && git commit -qm s); git submodule add -q "$B/sub" sm 2>&1; echo $?; git commit -qm sm; git submodule status | sed "s|$B|B|"; git clone -q --recurse-submodules . ../cloned 2>&1; echo $?; cat ../cloned/sm/s
step hooks; printf '#!/bin/sh\necho pre-commit $(git diff --cached --name-only | tr "\\n" " ")\ntest ! -e block\n' > .git/hooks/pre-commit; printf '#!/bin/sh\necho "[t] $(cat "$1")" > "$1"\n' > .git/hooks/commit-msg; printf '#!/bin/sh\necho post $(git log --format=%%s -1)\n' > .git/hooks/post-commit; chmod +x .git/hooks/*
echo h > h; git add h; git commit -qm hooked 2>&1; echo $?; git log --format=%s -1; touch block; echo i > h; git commit -qam refused 2>&1; echo $?; rm block; git checkout -q h; rm .git/hooks/pre-commit .git/hooks/commit-msg .git/hooks/post-commit
step push; git init -q --bare ../bare.git; git remote add o ../bare.git; git push -q o main 2>&1; echo $?; git --git-dir=../bare.git rev-parse main; printf '#!/bin/sh\nwhile read a b r; do echo got $r; done\n' > ../bare.git/hooks/pre-receive; chmod +x ../bare.git/hooks/pre-receive; echo p > p; git add p; git commit -qm p; git push -q o main 2>&1 | sed "s/ *$//"
step conflict; git checkout -q -b c1; echo one > c; git add c; git commit -qm c1; git checkout -q main; echo two > c; git add c; git commit -qm c2; git merge c1 2>&1; echo $?; cat c; git merge --abort; git cherry-pick c1 2>&1 | head -3; git cherry-pick --abort; git status --porcelain
step stash; echo dirty >> d0/f3; git stash -q; git status --porcelain; git stash pop -q; git status --porcelain; git checkout -q d0/f3
step am; git format-patch -q -1 c1 -o ../patches; git checkout -q -b am main~1; git am -q ../patches/*.patch 2>&1; echo $?; git log --format=%s -1; git checkout -q main
step grep-blame; git grep -c 'file 12' | wc -l; git blame d0/f1 | cut -c1-8 | tr '\n' ' '; echo; git log --oneline | wc -l
step archive; git archive --format=tar.gz -o ../a.tgz HEAD; echo $?; mkdir ../un; tar xzf ../a.tgz -C ../un; find ../un -type f | wc -l
step two; rm -f ../n1 ../n2; (i=0; n=0; while [ $i -lt 30 ]; do echo $i > ta; git add ta 2>>../e1 && git commit -qm ta$i -- ta >>../e1 2>&1 && n=$((n+1)); i=$((i+1)); done; echo $n > ../n1) & (i=0; n=0; while [ $i -lt 30 ]; do echo $i > tb; git add tb 2>>../e2 && git commit -qm tb$i -- tb >>../e2 2>&1 && n=$((n+1)); i=$((i+1)); done; echo $n > ../n2) & wait
[ $(git log --format=%s | grep -c '^t[ab]') = $(($(cat ../n1) + $(cat ../n2))) ] && echo counted || echo "MISCOUNT $(git log --format=%s | grep -c '^t[ab]') $(cat ../n1) $(cat ../n2)"
grep -hE '^(fatal|error):' ../e1 ../e2 | sed -E "s/'[^']*'/X/g" | grep -vE 'index.lock|Unable to create|cannot lock ref|unable to (write|lock)' | sort -u | head
test -e .git/index.lock && echo LOCKLEFT; git reset -q --hard; git fsck --full --no-dangling 2>&1; echo $?
step end; git gc -q 2>&1; git fsck --full --no-dangling 2>&1; echo $?; git status --porcelain | head
