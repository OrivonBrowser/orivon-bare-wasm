// covers:
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { say, go } = t
  const all = await t.within('60 at once', Promise.all(Array.from({ length: 60 }, (_, i) => t.watch(cp.spawn(kid, ['say', `n${i}`])))), 120000)
  say('60 at once', all?.every((r, i) => r.stdout === `n${i}` && r.events.join('|') === 'spawn|exit 0 null|close 0 null'), all?.filter((r, i) => r.stdout !== `n${i}`).length)
  const sleepers = Array.from({ length: 60 }, () => cp.spawn(kid, ['sleep', '60000', 'r']))
  const ready = await t.within('60 ready', Promise.all(sleepers.map((c) => t.printed(c, 'ready'))), 120000)
  say('60 alive', ready !== undefined, new Set(sleepers.map((c) => c.pid)).size)
  const ends = Promise.all(sleepers.map((c) => new Promise((resolve) => c.on('close', (code, signal) => resolve(signal)))))
  for (const c of sleepers) c.kill()
  say('60 killed', (await t.within('60 killed', ends))?.every((s) => s === 'SIGTERM'))
  let ok = 0
  for (let i = 0; i < 100; i++) { const r = await t.watch(cp.spawn(kid, ['say', 'x'])); if (r.stdout === 'x') ok++ }
  say('100 in turn', ok)
  const c = cp.spawn(kid, ['sleep', '300'])
  say('ref returns', String(c.ref()), String(c.unref()), typeof c.ref, typeof c.unref, typeof c.stdout.ref, typeof c.stdout.unref)
  c.unref(); c.unref(); c.ref(); c.ref(); c.unref()
  // Unreffed, its events still come while something else runs.
  const awake = setInterval(() => {}, 100)
  const r = await t.watch(c)
  clearInterval(awake)
  say('unreffed events', r.events, r.stdout)
  c.ref(); c.unref()
  say('after exit fine', c.exitCode)
}
