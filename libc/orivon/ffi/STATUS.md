# libffi

| name | state | what a developer reads |
|---|---|---|
| `ffi_prep_cif`, `ffi_prep_cif_var`, `ffi_call`, `ffi_get_struct_offsets` | full | Calls with scalar, structure, long double and variadic arguments, linked with `-lffi`. |
| `ffi_closure_alloc`, `ffi_prep_closure_loc` | full | Work in every build that links `-lffi`, in any thread and after `fork`. |
| calling a closure through a pointer of another type | different | WebAssembly traps a call whose type differs from the function's, where x86 often works by accident. |
