// What the cases share. A case prints facts that are the same on every run; DIR and KID stand for the folder and the program.
export function tools (h) {
  const { cp } = h
  const say = (...words) => { h.out(words.map((w) => typeof w === 'string' ? w : JSON.stringify(w, (k, v) => typeof v === 'bigint' ? `${v}n` : v)).join(' ').split(h.dir).join('DIR').split(h.kid).join('KID').split(h.sh).join('SH').split('/bin/sh').join('SH')) }
  const within = (what, promise, ms = 20000) => new Promise((resolve) => {
    const t = setTimeout(() => { say(what, 'HANG'); resolve(undefined) }, ms)
    promise.then((v) => { clearTimeout(t); resolve(v) }, (e) => { clearTimeout(t); say(what, 'REJECTED', shape(e)); resolve(undefined) })
  })
  const shape = (e) => e === undefined || e === null ? 'none' : [e.name, e.code, e.errno, e.syscall, e.path, e.spawnargs, e.signal, e.killed, e.status].map((v) => v === undefined ? '-' : v === null ? 'null' : Array.isArray(v) ? JSON.stringify(v) : String(v)).join(' ')
  /** A child's events in order, its output and its end. */
  function watch (child, give) {
    return new Promise((resolve) => {
      const r = { events: [], out: [], err: [] }
      child.on('spawn', () => r.events.push('spawn'))
      child.on('exit', (code, signal) => r.events.push(`exit ${code} ${signal}`))
      child.on('error', (e) => { r.events.push(`error ${e.code}`); r.error = e })
      child.on('close', (code, signal) => { r.events.push(`close ${code} ${signal}`); r.stdout = Buffer.concat(r.out).toString(); r.stderr = Buffer.concat(r.err).toString(); resolve(r) })
      child.stdout?.on('data', (c) => r.out.push(c))
      child.stderr?.on('data', (c) => r.err.push(c))
      give?.(child, r)
    })
  }
  const brief = (r) => r === undefined ? 'nothing' : `${r.events.join(' | ')} out=${JSON.stringify(cut(r.stdout))}${r.stderr ? ` err=${JSON.stringify(cut(r.stderr))}` : ''}`
  const cut = (s) => s.length <= 300 ? s : `${s.slice(0, 40)}...(${s.length})`
  /** spawn the program with `args`, its input ended unless `keep`. */
  async function go (what, args, options, { keep, give, program } = {}) {
    let child
    try { child = cp.spawn(program ?? h.kid, args, options) } catch (e) { say(what, 'threw', shape(e)); return undefined }
    const done = watch(child, give)
    if (!keep) { child.stdin?.on('error', () => {}); child.stdin?.end() }
    const r = await within(what, done)
    if (r === undefined) { try { child.kill('SIGKILL') } catch {} return undefined }
    say(what, brief(r))
    return r
  }
  /** What the call throws, or 'returned'. */
  function throwing (what, call) {
    try { const c = call(); c?.on?.('error', () => {}); c?.stdin?.end(); say(what, 'returned') } catch (e) { say(what, 'threw', e.name, String(e.code)) }
  }
  /** exec or execFile, told by the callback and by the child. */
  function called (what, start) {
    return within(what, new Promise((resolve) => {
      const events = []
      let told
      const child = start((error, stdout, stderr) => { told = { error, stdout, stderr }; events.push('callback') })
      child.on('exit', (c, s) => events.push(`exit ${c} ${s}`))
      child.on('error', (e) => events.push(`error ${e.code}`))
      child.on('close', (c, s) => { events.push(`close ${c} ${s}`); setTimeout(() => resolve({ ...told, events, child }), 20) })
    }))
  }
  const text = (v) => v === undefined ? 'undefined' : v === null ? 'null' : typeof v === 'string' ? `s${JSON.stringify(cut(v))}` : `b${v.length}:${JSON.stringify(cut(Buffer.from(v).toString('latin1')))}`
  async function exec (what, start) {
    const r = await called(what, start)
    if (r !== undefined) say(what, r.events.join(' | '), 'out=' + text(r.stdout), 'err=' + text(r.stderr), r.error ? `error=${shape(r.error)} msg=${JSON.stringify(cut(r.error.message))} cmd=${JSON.stringify(r.error.cmd ?? null)}` : 'ok')
    return r
  }
  function sync (what, call) {
    try { const v = call(); say(what, 'gave', v !== null && typeof v === 'object' && 'status' in v ? `status=${v.status} signal=${v.signal} out=${text(v.stdout)} err=${text(v.stderr)} output=${Array.isArray(v.output) ? v.output.length : v.output} pid=${typeof v.pid}${v.error ? ` error=${shape(v.error)}` : ''}` : text(v)) } catch (e) { say(what, 'threw', shape(e), 'out=' + text(e.stdout), 'err=' + text(e.stderr)) }
  }
  const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
  /** Resolves once the child has printed `word`. */
  const printed = (child, word) => new Promise((resolve) => { let all = ''; const on = (c) => { all += c; if (all.includes(word)) { child.stdout.off('data', on); resolve() } }; child.stdout.on('data', on) })
  return { say, shape, watch, brief, go, throwing, called, exec, sync, text, sleep, within, printed, cut }
}
