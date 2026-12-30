// covers: s:maxBuffer s:encoding
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { say, exec, sync, throwing } = t
  // A child that stays after its output, so that whether it is killed is no race with its own exit.
  const file = (what, args, options) => exec(what, (cb) => cp.execFile(kid, args[0] === 'out' ? ['outstay', ...args.slice(1)] : args, options, cb))
  await file('max exact', ['out', '100'], { maxBuffer: 100 })
  await file('max over by one', ['out', '101'], { maxBuffer: 100 })
  await file('max zero empty', ['out', '0'], { maxBuffer: 0 })
  await file('max zero one', ['out', '1'], { maxBuffer: 0 })
  await file('max stderr', ['out', '200', '2'], { maxBuffer: 100 })
  await file('max each stream', ['both', '80', '80'], { maxBuffer: 100 })
  await file('max default fits', ['out', String(1024 * 1024)], {})
  await file('max default over', ['out', String(1024 * 1024 + 1)], {})
  await file('max infinity', ['out', String(5 * 1024 * 1024)], { maxBuffer: Infinity })
  // The child ends by the kill or by its own failed write, whichever is first: only what the caller is told.
  await t.within('max big over', new Promise((resolve) => cp.execFile(kid, ['out', String(20 * 1024 * 1024)], { maxBuffer: 3 * 1024 * 1024 }, (e, out) => { say('max big over', e?.code, e?.message, out.length); resolve() })))
  await file('max latin1 over', ['out', '101'], { maxBuffer: 100, encoding: 'latin1' })
  await file('max buffer over', ['out', '101'], { maxBuffer: 100, encoding: 'buffer' })
  await exec('max exec', (cb) => cp.exec(`${kid} outstay 101`, { maxBuffer: 100 }, cb))
  await exec('max multibyte bytes', (cb) => cp.exec("printf 'ééééé'; sleep 1", { maxBuffer: 6 }, cb))
  await exec('max multibyte buffer', (cb) => cp.exec("printf 'ééééé'; sleep 1", { maxBuffer: 6, encoding: 'buffer' }, cb))
  throwing('max negative', () => cp.execFile(kid, ['say'], { maxBuffer: -1 }, () => {}))
  throwing('max string', () => cp.execFile(kid, ['say'], { maxBuffer: '10' }, () => {}))
  throwing('max NaN', () => cp.execFile(kid, ['say'], { maxBuffer: NaN }, () => {}))
  sync('max sync exact', () => cp.spawnSync(kid, ['out', '100'], { maxBuffer: 100, encoding: 'utf8' }))
  sync('max sync over', () => { const r = cp.spawnSync(kid, ['outstay', '101'], { maxBuffer: 100, encoding: 'utf8' }); return { ...r, stdout: typeof r.stdout === 'string' && r.stdout.length > 100 ? 'longer than max' : r.stdout } })
  sync('max execFileSync over', () => cp.execFileSync(kid, ['out', '300000'], { maxBuffer: 1000 }).length > 0 ? 'output' : 'none')
  sync('max execSync over', () => cp.execSync(`${kid} out 3000000`).length)
  sync('max sync infinity', () => cp.execFileSync(kid, ['out', '3000000'], { maxBuffer: Infinity }).length + '')

  const text = 'h\\303\\251 \\342\\202\\254\\n'
  for (const encoding of [undefined, 'utf8', 'utf-8', 'buffer', null, 'latin1', 'hex', 'base64', 'ucs2', 'ascii', 'binary', 'nonsense', '', 'UTF8']) {
    const options = encoding === undefined ? {} : { encoding }
    await exec(`enc exec ${encoding}`, (cb) => cp.exec(`printf '${text}'`, options, cb))
    sync(`enc execFileSync ${encoding}`, () => cp.execFileSync(kid, ['say', 'hé'], options))
    sync(`enc spawnSync ${encoding}`, () => cp.spawnSync(kid, ['say', 'hé', 'errö'], options))
  }
  const c = cp.spawn(kid, ['say', 'hé'], { encoding: 'utf8' })
  const first = await new Promise((resolve) => c.stdout.once('data', resolve))
  say('enc spawn ignores', typeof first, first.length)
  await t.watch(c)
  const d = cp.spawn(kid, ['say', 'hé'])
  d.stdout.setEncoding('utf8')
  const got = await new Promise((resolve) => d.stdout.once('data', resolve))
  say('enc setEncoding', typeof got, got)
  await t.watch(d)
  // A character cut across two chunks arrives whole.
  await exec('enc split', (cb) => cp.exec("printf '\\303'; sleep 0.2; printf '\\251\\n'", cb))
  await file('enc large utf8', ['out', '200000'], { encoding: 'utf8' })
}
