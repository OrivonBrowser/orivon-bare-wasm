# Use of these programs, compared with Linux
Each runs on Linux and in a tab; the two outputs are compared.
- `git-work.sh [files]`: add, commit, gc, fsck, rebase -i, bisect, worktree, submodules, hooks, push, merge, two gits at once.
- `git-net.sh`: clone, push, fetch over git:// (`git daemon --port=19418`) and http (`node git-http-server.mjs 18080 <git-http-backend>`).
- `git-commit-loop.sh`, `git-check.sh`: commits until the tab is killed, then `fsck` of what is left.
- `git-time.sh`: the time of add, status, commit and gc on 2,000 files.
- `screen.py <steps.json> -- <command>`: types the steps on an 80x24 terminal and prints every screen (needs pyte).
