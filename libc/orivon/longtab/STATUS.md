# A tab that stays open all day

Measured in headless Chromium 159 with the host's kernel, and in an app tab.

| name | level | what a developer reads |
|---|---|---|
| A shell loop that forks thousands of times | full | 2,000 rounds of fork and exec run; memory stays level. |
| Thousands of programs one after another in one program | full | 2,000 started by fork or posix_spawn, with threads or killed, all run. |
| A server with 50 connections a second for ten minutes | full | 23,000 connections, a thread or a child each; memory and Workers stay level. |
| A shell loop with `sleep 0.1` | full | 1,800 rounds; memory stays level. |
| A program for each request from the page | full | 1,000 in one tab; memory 1.2 times that after 100. |
| Ending many running programs with `child.kill` | limit | The browser may be slow to end their threads; 60 kills of 6 processes each stayed bounded. |

`tab-spec.patch` adds the 1,000 programs check to Orivon's `test/node-runtime/e2e-wasix-library.test.ts`.
