// covers: s:stdio
// Many small writes: how long they take together, that the first is not held back, and that none is lost at the end.
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { say } = t
  const run = async (what, args, limit, give) => {
    const from = Date.now()
    const child = cp.spawn(kid, args)
    const r = await t.within(what, t.watch(child, give), 60000)
    const took = Date.now() - from
    if (r === undefined) { child.kill('SIGKILL'); return undefined }
    say(what, r.events, r.stdout.length, r.stderr.length, took < limit ? 'fast' : 'SLOW')
    if (took >= limit) console.error(`${what}: ${took} ms`)
    return r
  }
  const lines = (n) => Array.from({ length: n }, (_, i) => `${i}\n`).join('')
  const r = await run('20000 lines', ['lines', '20000'], 6000)
  say('all of them in order', r?.stdout === lines(20000))
  const e = await run('20000 lines in turn', ['turns', '20000'], 15000)
  say('all of them in order', e?.stdout === lines(20000), e?.stderr === lines(20000))
  // The first bytes come while the program goes on.
  {
    const child = cp.spawn(kid, ['prompt', '1500'])
    const from = Date.now()
    const at = []
    child.stdout.on('data', (c) => at.push(`${String(c).trim()} ${Date.now() - from < 1200 ? 'at once' : 'later'}`))
    await t.within('prompt', new Promise((resolve) => child.on('close', resolve)))
    say('prompt', [...new Set(at.flatMap((one) => one.startsWith(' ') ? [] : [one]))])
  }
  const n = 20000
  const c = await run('cat of 20000 writes', ['cat'], 15000, (child) => { for (let i = 0; i < n; i++) child.stdin.write(`${i}\n`); child.stdin.end() })
  say('all of them in order', c?.stdout === lines(n))
  // Between two programs through the page.
  {
    const from = Date.now()
    const one = cp.spawn(kid, ['lines', '20000'])
    const two = cp.spawn(kid, ['cat'])
    one.stdout.pipe(two.stdin)
    const r = await t.within('between two', t.watch(two), 60000)
    say('between two', r?.stdout === lines(20000), Date.now() - from < 15000 ? 'fast' : 'SLOW')
  }
  // Killed or ended right after: what was written before is there.
  for (const how of ['exit', 'abort', 'raise']) {
    const r = await run(`written before ${how}`, ['lines', '3000', how], 6000)
    say('all of it', r?.stdout === lines(3000))
  }
  // A program that does not wait is told when there is no room, and goes on when there is.
  {
    const child = cp.spawn(kid, ['nonblock', '2000000'])
    let all = ''
    await t.within('nonblock start', new Promise((resolve) => child.stderr.once('data', resolve)))
    child.stdout.on('data', (c) => { all += c })
    const [code] = await t.within('nonblock', new Promise((resolve) => child.on('close', (...a) => resolve(a)))) ?? []
    say('nonblock', code, all === Array.from({ length: 250000 }, (_, i) => `${String(i).padStart(7, '0')}\n`).join(''))
  }
}
