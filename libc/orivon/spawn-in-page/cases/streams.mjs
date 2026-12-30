// covers: s:stdio
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { say, go } = t
  const size = 200 * 1024 * 1024
  const c = cp.spawn(kid, ['out', String(size)])
  let total = 0; let good = true
  c.stdout.on('data', (d) => { if (d[0] !== 97 + (total % 65536) % 26) good = false; total += d.length })
  const r = await t.within('200MB out', t.watch(c, undefined), 280000)
  say('200MB out', total, good, r?.events.at(-1))

  const u = cp.spawn(kid, ['count', '600'])
  const block = Buffer.alloc(1 << 20, 'x')
  let sent = 0; let waits = 0; let firstFalse = -1
  const ru = t.watch(u)
  while (sent < size) {
    const ok = u.stdin.write(block)
    sent += block.length
    if (!ok) { if (firstFalse < 0) firstFalse = sent; waits++; await new Promise((resolve) => u.stdin.once('drain', resolve)) }
  }
  u.stdin.end()
  say('200MB in', t.brief(await t.within('200MB in', ru, 280000)), 'waited', waits > 100, 'first false within', firstFalse > 0 && firstFalse <= 8 << 20)

  // A reader that is paused holds the writer: nothing is lost and nothing is taken for it.
  const p = cp.spawn(kid, ['out', String(30 << 20)])
  let ended = false
  p.on('exit', () => { ended = true })
  await t.sleep(1500)
  say('paused: writer still runs', !ended, 'buffered under 4MB', p.stdout.readableLength < 4 << 20)
  let n = 0
  p.stdout.on('data', (d) => { n += d.length })
  await t.watch(p)
  say('paused then read', n)

  // read() and async iteration.
  const q = cp.spawn(kid, ['out', String(5 << 20)])
  let m = 0
  for await (const d of q.stdout) m += d.length
  say('iterated', m, q.exitCode === null || q.exitCode === 0)
  const rq = cp.spawn(kid, ['out', '1000000'])
  let k = 0
  rq.stdout.on('readable', () => { let d; while ((d = rq.stdout.read(4096)) !== null) k += d.length })
  await t.watch(rq, (child) => child.stdout.removeAllListeners('data'))
  say('readable', k)

  // Output nobody reads: the child is not held, or is held; close waits for it.
  const s = cp.spawn(kid, ['out', '1000'])
  const ev = []
  s.on('exit', (code) => ev.push('exit ' + code)); s.on('close', (code) => ev.push('close ' + code))
  await t.sleep(1000)
  say('unread small', ev)
  s.stdout.resume()
  await t.sleep(500)
  say('unread then resumed', ev)

  // The child ends without reading what is being written.
  await go('write to the dead', ['say', 'bye'], {}, { keep: true, give: (child, rr) => {
    child.stdin.on('error', (e) => say('stdin error', e.code))
    child.on('exit', () => { say('after exit writable', child.stdin.writable, child.stdin.destroyed); child.stdin.write('late', (e) => say('late write', e?.code)) })
  } })
  await go('flood the one who leaves', ['exit', '0'], {}, { keep: true, give: (child) => {
    let code = 'none'
    child.stdin.on('error', (e) => { code = e.code })
    child.stdin.write(Buffer.alloc(8 << 20))
    child.on('close', () => say('flooded', code))
  } })
  await go('closes its stdin', ['closein', '500'], {}, { keep: true, give: (child) => {
    child.stdin.on('error', (e) => say('closein error', e.code))
    child.stdin.write('go')
    t.printed(child, 'read').then(async () => { await t.sleep(200); child.stdin.write('more', (e) => say('write after child closed', e?.code)) })
  } })
  // stdin never closed: the child still ends and close still comes.
  await go('stdin never closed', ['say', 'done'], {}, { keep: true })
  await go('stdin never closed reader killed', ['cat'], {}, { keep: true, give: (child) => { child.stdin.write('a'); t.printed(child, 'a').then(() => child.kill()) } })
  await go('stdin destroy', ['count'], {}, { keep: true, give: (child) => { child.stdin.write('abc', () => child.stdin.destroy()) } })
  await go('stdin end with data', ['cat'], {}, { keep: true, give: (child) => child.stdin.end('last words') })
  await go('stdin empty writes', ['cat'], {}, { keep: true, give: (child) => { child.stdin.write(''); child.stdin.write(Buffer.alloc(0)); child.stdin.end('z') } })
  await go('stdin strings encodings', ['cat'], {}, { keep: true, give: (child) => { child.stdin.write('é', 'latin1'); child.stdin.write('é'); child.stdin.write('4142', 'hex'); child.stdin.end('QQ==', 'base64') } })
  await go('closes its output', ['closeout', '500'], {}, { give: (child) => { child.stdout.on('end', () => say('out ended, running', child.exitCode === null)) } })
  await go('stdout destroy', ['out', String(10 << 20)], {}, { give: (child) => child.stdout.once('data', () => child.stdout.destroy()) })
  await go('ping pong', ['cat'], {}, { keep: true, give: (child) => {
    let n = 0; let got = ''
    child.stdout.on('data', (d) => { got += d; if (got.endsWith('\n')) { got = ''; if (++n === 500) { say('rounds', n); child.stdin.end() } else child.stdin.write(`m${n}\n`) } })
    child.stdin.write('m0\n')
    child.stdout.removeAllListeners('data'); child.stdout.on('data', (d) => { got += d; if (got.endsWith('\n')) { got = ''; if (++n === 500) { say('rounds', n); child.stdin.end() } else child.stdin.write(`m${n}\n`) } })
  } })
}
