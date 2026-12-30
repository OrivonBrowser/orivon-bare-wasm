// tab only: what a tab has room for at once is its own, where Linux has room for all.
// covers:
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const { say, sleep } = tools(h)
  const seen = (children) => children.map((c) => {
    const one = { c, out: '', events: [] }
    c.stdout.on('data', (d) => { one.out += d })
    c.on('spawn', () => one.events.push('spawn'))
    c.on('error', (e) => one.events.push(`error ${e.code}`))
    c.on('exit', (code, signal) => one.events.push(`exit ${code} ${signal}`))
    c.on('close', () => { one.closed = true })
    return one
  })
  const until = async (all, ok, ms) => { for (const end = Date.now() + ms; Date.now() < end; await sleep(20)) if (all.every(ok)) return true; return false }
  const tally = (all) => { const how = {}; for (const { out, events, closed } of all) { const k = `${out.trim()}|${events.join('|')}|${closed ? 'closed' : 'open'}`; how[k] = (how[k] ?? 0) + 1 } return how }
  const starts = (many) => seen(Array.from({ length: many }, () => cp.spawn(kid, ['sleep', '600000', 'r'])))
  const check = (what, good, all, began) => { const how = tally(all); console.log(`crowd ${what} ${Date.now() - began} ms ${JSON.stringify(how)}`); say(good ? 'ok' : 'WRONG', what, ...(good ? [] : [how])) }

  // As many as were asked for run, or those that cannot are refused with an error that says so: none ends by itself, none says nothing.
  for (const many of [60, 100, 200]) {
    let began = Date.now()
    const all = starts(many)
    const settled = await until(all, (one) => one.out !== '' || one.closed, 90000)
    const up = all.filter((one) => one.out === 'ready\n' && one.events.join() === 'spawn').length
    const refused = all.filter((one) => one.out === '' && one.events[0] === 'error ENOMEM').length
    check(`${many} at once`, settled && up + refused === many && up >= Math.min(many, 60), all, began)
    began = Date.now()
    for (const one of all) if (!one.closed) one.c.kill()
    const over = await until(all, (one) => one.closed, 20000)
    check(`${many} killed`, over && all.every((one) => one.events.at(-1) === 'exit null SIGTERM' || one.events[0] === 'error ENOMEM'), all, began)
  }
  // Killed at any moment of its start, each ends, by the signal it was sent.
  for (const [round, signal] of ['SIGTERM', 'SIGKILL', 'SIGTERM', 'SIGKILL'].entries()) {
    const began = Date.now()
    const all = starts(80)
    await Promise.all(all.map(async ({ c }) => { await sleep(Math.random() * (round < 2 ? 1500 : 12000)); c.kill(signal) }))
    const over = await until(all, (one) => one.closed, 20000)
    check(`80 killed as they start, ${round} ${signal}`, over && all.every((one) => one.events.at(-1) === `exit null ${signal}` || one.events[0] === 'error ENOMEM'), all, began)
  }
  const [last] = seen([cp.spawn(kid, ['say', 'last'])])
  say(await until([last], (one) => one.closed, 30000) && last.out === 'last' ? 'ok' : 'WRONG', 'one more after them', last.out, last.events)
}
