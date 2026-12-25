# GNU regular expressions

| name | state | what a program sees |
|---|---|---|
| `re_compile_pattern`, `re_set_syntax`, `re_syntax_options` | different | Every glibc syntax. A repeated `{m,n}` and `\`` or `\'` after a newline behave otherwise. |
| `re_search`, `re_match`, `re_search_2`, `re_match_2`, `re_set_registers` | different | As glibc, but a zero byte in the text ends it. |
| `re_compile_fastmap` | full | Every byte may start a match, which is all a program may rely on. |
| `REG_STARTEND` | different | As glibc, but a zero byte in the range ends the text. |
