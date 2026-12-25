# The calls, headers, files and options no other folder covers

`rows.tsv` gives the level of each thing a Linux program asks for, with the test that shows it. `still-missing.tsv` lists what programs on a desktop Linux import that this library does not have, by the number of files that import it.

| name | level | what a developer reads |
|---|---|---|
| `parse_printf_format`, `rawmemchr`, `canonicalize_file_name`, `rpmatch`, `getprotobyname_r`, `getprotobynumber_r`, `innetgr`, `pthread_cond_clockwait` | full | As on Linux. |
| `err`, `warn` and the program's own name | full | The name is set before `main`. |
| `ether_line`, `ether_ntohost`, `ether_hostton`, `sockatmark` | full | Declared and answering; no urgent data arrives, so the mark is never reached. |
| Socket options | different | Each is kept, answered or refused as Linux does for an ordinary user, except where `rows.tsv` says otherwise. |
| x86 inline assembly | limit | Does not compile. |
| Native libraries | limit | Only WebAssembly loads. |
| `re_compile_pattern` and the rest of the GNU regular expression calls | limit | Not provided; `regcomp` is. |
