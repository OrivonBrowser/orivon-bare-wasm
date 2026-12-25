# File requests

In an Orivon tab each call that names a path is one request of the site's budget (200 at once, then 100 a second). The
host asks as few as it can.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `stat`, `access`, `open` of a path just looked at or listed | different | A change made by someone who tells nobody, such as a file manager, is seen up to 500 ms later. |
| a new mode or time of a file | different | It reaches the site's store within 100 ms, at `fsync` or at the program's end; the program's own calls see it at once. |
| requests for listing, copying, unpacking, building | limit | About 1 a file to list, 3.5 to copy, 5 to unpack, 7 a `make` target; in a tab 100 a second. |
| `link` then `unlink` of the first name (`git add`) | limit | About 22 requests; `git add` takes about 30 a file, 8 with git's `core.createObject=rename`. |
| `link` whose names both stay | limit | About 12 requests, and about 10 to unlink one of them. |
| SQLite in WAL mode | full | 200 inserts and reads take about 20 requests. |
| `readdir` with types, `utimes`, `chmod`, `link` in one request | needs orivon | Each costs several requests today, because `orivon.fs` has no call for it. |

## Counted

`files-seen.test.ts` and `files-vfs.test.ts` in the host hold the counts. Requests, before and now, for 200 files
(`make`: 50 targets), on a site that has made no hard link:

| program | before | now |
|---|---|---|
| `tar c` | 708 | 453 |
| `tar x` | 4589 | 917 |
| `cp -r` | 1597 | 696 |
| `rm -r` | 1052 | 536 |
| `make`, 50 targets | 4991 | 360 |
| `make`, nothing to do | 225 | 112 |
| files written by `>` | 401 | 401 |
| `git init` | 203 | 118 |
| `git add` | 9318 | 6167 |
| `git commit` | 1315 | 920 |
| `git status` | 657 | 285 |

`find` and `ls -lR` ask 243 (before, on a site with hard links: 515 and 521).

## A link and an unlink

`link()` has made the link when it answers, and `unlink()` has removed the name: nothing is held back.

A `link`, in a site that has a hard link already, is 12 requests: a look at each of the new name and its folder and at the
store's state; take the store's token (a rename), read it, write what is about to be done, write the first name's entry,
rename the bytes to the hidden file, make an empty file at the first name, write the second name's entry, make its empty
file, give the token back. Each write is what a kernel that dies leaves for the next one to finish from, so none is cut.

An `unlink` of one of the two names is 10: take the token, read it, write what is about to be done, remove the name, read
and remove its entry, rename the bytes back under the other name, read and remove that one's entry, give the token back.
The reads before a removal keep a holder that lost the token from removing another path's entry.

## With a hard link made

The same 200 files under Node 24, counted outside a tab. `git` makes the site's first hard link, and from then on every
removal and rename takes the store's token.

| program | requests |
|---|---|
| `git init` | 76 |
| `git add` | 6090 (1617 with `core.createObject=rename`) |
| `git commit` | 651 |
| `git status` | 263 |
| `git fsck` | 919 |
| `tar c` | 409 |
| `tar x` | 825 |
| `cp -r` | 720 |
| `rm -r`, after `git add` | 1015 (409 on a site with no hard link) |

Two processes that `git add` the same 2,000 files into one repository at once both succeed, `git fsck --full` passes and
no hidden file is left in the store.

## Seconds in an Orivon tab

The same programs, one run each, host 48f25a64 before and this branch now.

| step | before | now |
|---|---|---|
| 2,000 files written by `>` | 59 | 19 |
| `python3 -c 'print(1)'`, standard library in a zip | 3.1 to 3.4 | 3.4 to 3.8 |
| `import json, asyncio` | 6 to 7 | 6 to 9 |

`python` asks 373 requests to start and 638 with `import json, asyncio` (counted outside a tab).

## Other sequences, requests for 200 files (50 for `mkdir` and `chmod`)

`tar c` 447, `tar x` 908, `cp -r` 681, `cp -rp` 906, `rm -r` 493, `mkdir` with `chmod` 307. What is left is about one
record file a file where a time or a mode is kept, which needs `orivon.fs`.
