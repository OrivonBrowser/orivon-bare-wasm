// Runs one module's _start over a host of a few calls; answers the milliseconds it took and what it wrote last.
// The same text runs in Node and in a page's Worker.
async function runOne (bytes, variant, args, lib) {
  let code = bytes
  if (variant === 'checked') code = lib.addArena(bytes, 'inline', false)
  if (variant === 'elided') code = lib.addArena(bytes, 'inline', true)
  if (variant !== 'unshared') code = lib.followMemoryGrowth(code)
  const module = await WebAssembly.compile(code)
  const memory = new WebAssembly.Memory({ initial: 4096, maximum: 49152, shared: true })
  const arena = new WebAssembly.Memory({ initial: 0, maximum: 16384, shared: true })
  let out = ''
  const view = () => new DataView(memory.buffer)
  const imports = {}
  for (const { module: from, name, kind } of WebAssembly.Module.imports(module)) {
    imports[from] ??= {}
    if (kind === 'memory') imports[from][name] = name === '__orivon_arena' ? arena : memory
    // The raw system call answers a 64-bit number.
    else imports[from][name] = name === 'syscall' ? () => 0n : () => 0
  }
  const wasi = imports.wasi_snapshot_preview1
  const u32 = (at, value) => view().setUint32(at, value, true)
  wasi.fd_write = (fd, iovs, count, written) => {
    let total = 0
    for (let i = 0; i < count; i++) {
      const at = view().getUint32(iovs + i * 8, true), length = view().getUint32(iovs + i * 8 + 4, true)
      out += String.fromCharCode(...new Uint8Array(memory.buffer).slice(at, at + Math.min(length, 4000)))
      total += length
    }
    u32(written, total)
    return 0
  }
  wasi.args_sizes_get = (count, size) => { u32(count, args.length); u32(size, args.join('\0').length + 1); return 0 }
  wasi.args_get = (argv, at) => {
    for (const arg of args) {
      u32(argv, at); argv += 4
      for (const c of arg + '\0') new Uint8Array(memory.buffer)[at++] = c.charCodeAt(0)
    }
    return 0
  }
  wasi.environ_sizes_get = (count, size) => { u32(count, 0); u32(size, 0); return 0 }
  wasi.clock_time_get = (id, precision, at) => { view().setBigUint64(at, BigInt(Math.round(performance.now() * 1e6)), true); return 0 }
  wasi.fd_prestat_get = () => 8
  const exit = (code) => { throw new Error('exit ' + code) }
  wasi.proc_exit = exit
  if (imports.wasix_32v1?.proc_exit2) imports.wasix_32v1.proc_exit2 = exit
  const instance = await WebAssembly.instantiate(module, imports)
  const from = performance.now()
  try { instance.exports._start() } catch (error) { if (!String(error).includes('exit 0')) out += 'ERR ' + error }
  return { ms: performance.now() - from, out: out.slice(-200), size: code.length }
}
