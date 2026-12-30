export HOME=/tmp GIT_CONFIG_NOSYSTEM=1
cd /tmp/k || exit 9
ls .git/*.lock .git/refs/heads/*.lock 2>/dev/null
git fsck --full --no-dangling 2>&1; echo fsck $?
git log --oneline | head -2; echo count $(git log --oneline | wc -l)
git status --porcelain 2>&1 | head -5
find .git/objects -type f -size 0 | head
