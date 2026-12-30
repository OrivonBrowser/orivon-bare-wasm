// covers: s:signal s:timeout s:killSignal s:child[Symbol.dispose]
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { say, go, exec, sync, throwing, shape } = t
  await go('timeout hits', ['sleep', '5000'], { timeout: 200 })
  await go('timeout misses', ['sleep', '50'], { timeout: 5000 })
  await go('timeout zero', ['sleep', '50'], { timeout: 0 })
  await go('timeout killSignal trapped', ['trap'], { timeout: 1500, killSignal: 'SIGUSR1' })
  await go('timeout killSignal number', ['sleep', '5000'], { timeout: 200, killSignal: 9 })
  await go('timeout deaf', ['deaf', '600'], { timeout: 300 })
  await go('timeout deaf kill', ['deaf', '5000'], { timeout: 300, killSignal: 'SIGKILL' })
  await go('timeout undefined signal', ['sleep', '5000'], { timeout: 200, killSignal: undefined })
  throwing('timeout negative', () => cp.spawn(kid, ['say'], { timeout: -1 }))
  throwing('timeout float', () => cp.spawn(kid, ['say'], { timeout: 1.5 }))
  throwing('timeout string', () => cp.spawn(kid, ['say'], { timeout: '10' }))
  throwing('killSignal unknown', () => cp.spawn(kid, ['say'], { killSignal: 'SIGNOPE' }))
  throwing('killSignal 999', () => cp.spawn(kid, ['say'], { killSignal: 999 }))
  throwing('killSignal object', () => cp.spawn(kid, ['say'], { killSignal: {} }))
  await go('killSignal lower', ['sleep', '5000'], { timeout: 200, killSignal: 'sigint' })
  await exec('timeout exec', (cb) => cp.execFile(kid, ['sleep', '5000', 'r'], { timeout: 400 }, cb))
  await exec('timeout exec trapped', (cb) => cp.execFile(kid, ['trap'], { timeout: 1500, killSignal: 'SIGHUP' }, cb))
  await exec('timeout exec shell', (cb) => cp.exec('sleep 3', { timeout: 200 }, cb))
  sync('timeout sync', () => cp.spawnSync(kid, ['sleep', '9000', 'r'], { timeout: 3000, encoding: 'utf8' }))
  sync('timeout sync killSignal', () => cp.spawnSync(kid, ['deaf', '3600'], { timeout: 3000, encoding: 'utf8' }))
  sync('timeout execSync', () => cp.execSync('sleep 3', { timeout: 300 }))
  sync('timeout execFileSync kill', () => cp.execFileSync(kid, ['sleep', '5000'], { timeout: 300, killSignal: 'SIGKILL' }))

  // AbortSignal.
  const run = async (what, args, make, options = {}) => {
    const ac = new AbortController()
    await go(what, args, { signal: ac.signal, ...options }, { give: (child, r) => {
      child.on('error', (e) => say(what, 'error', e.name, e.code, e.message, e.cause === undefined ? '-' : String(e.cause?.name ?? e.cause)))
      make(ac, child, r)
    } })
  }
  await run('abort later', ['sleep', '5000'], (ac) => setTimeout(() => ac.abort(), 200))
  await run('abort at once', ['sleep', '5000'], (ac) => ac.abort())
  await run('abort reason', ['sleep', '5000'], (ac) => setTimeout(() => ac.abort(new Error('mine')), 100))
  await run('abort killSignal', ['sleep', '5000'], (ac) => setTimeout(() => ac.abort(), 200), { killSignal: 'SIGINT' })
  await run('abort trapped', ['trap'], (ac, child) => t.printed(child, 'ready').then(() => ac.abort()), { killSignal: 'SIGUSR2' })
  await run('abort after exit', ['say', 'x'], (ac, child) => child.on('exit', () => ac.abort()))
  await go('abort before', ['sleep', '5000'], { signal: AbortSignal.abort() }, { give: (child) => child.on('error', (e) => say('abort before error', e.name, e.code)) })
  await go('abort timeout()', ['sleep', '5000'], { signal: AbortSignal.timeout(200) }, { give: (child) => child.on('error', (e) => say('abort timeout() error', e.name, e.code, String(e.cause?.name))) })
  throwing('signal not a signal', () => cp.spawn(kid, ['say'], { signal: {} }))
  throwing('signal string', () => cp.spawn(kid, ['say'], { signal: 'SIGINT' }))
  const two = new AbortController()
  const both = ['a', 'b'].map((n) => { const r = t.watch(cp.spawn(kid, ['sleep', '5000'], { signal: two.signal })); return r.then((x) => [n, x.events.join('|')]) })
  setTimeout(() => two.abort(), 1500)
  say('abort shared', (await Promise.all(both)).map((x) => x.join(' ')))
  for (const [what, start] of [['execFile', (signal, cb) => cp.execFile(kid, ['sleep', '5000'], { signal }, cb)], ['exec', (signal, cb) => cp.exec('sleep 5', { signal }, cb)]]) {
    const ac = new AbortController()
    setTimeout(() => ac.abort(), 200)
    await exec(`abort ${what}`, (cb) => start(ac.signal, cb))
    await exec(`abort before ${what}`, (cb) => start(AbortSignal.abort(), cb))
  }
  sync('abort sync ignored', () => cp.spawnSync(kid, ['say', 'x'], { signal: AbortSignal.abort(), encoding: 'utf8' }))

  // Symbol.dispose.
  await go('dispose', ['sleep', '5000'], {}, { give: (child) => { say('dispose is', typeof child[Symbol.dispose]); child[Symbol.dispose](); say('dispose killed', child.killed, child.signalCode, child.exitCode) } })
  await go('dispose trapped', ['trap'], {}, { give: (child) => t.printed(child, 'ready').then(() => child[Symbol.dispose]()) })
  const gone = await go('dispose after exit', ['say', 'x'], {})
  if (gone !== undefined) {
    const c = cp.spawn(kid, ['say', 'y'])
    await t.watch(c)
    say('dispose exited', String(c[Symbol.dispose]()), c.killed, c.exitCode, c.signalCode)
  }
  await go('dispose twice', ['sleep', '5000'], {}, { give: (child) => { child[Symbol.dispose](); child[Symbol.dispose]() } })
  await t.sleep(300)
}
