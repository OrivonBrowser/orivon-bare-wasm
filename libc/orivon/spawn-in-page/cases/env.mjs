// covers: s:env
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { go, exec, sync, throwing } = t
  await go('env given', ['environ'], { env: { B: '2', A: '1', E: '', 'WITH SPACE': 'x y', EQ: 'a=b', U: undefined, N: null, NUM: 5 } })
  await go('env empty', ['environ'], { env: {} })
  process.env.SPAWN_IN_PAGE_MARK = 'inherited'
  await go('env default', ['env', 'SPAWN_IN_PAGE_MARK', 'NOT_SET'])
  await go('env null', ['env', 'SPAWN_IN_PAGE_MARK'], { env: null })
  await go('env replaced', ['env', 'SPAWN_IN_PAGE_MARK', 'A'], { env: { A: 'z' } })
  const proto = Object.create({ FROMPROTO: 'p' })
  proto.OWN = 'o'
  await go('env prototype', ['environ'], { env: proto })
  await go('env large', ['env', 'BIG'], { env: { BIG: 'v'.repeat(200000).slice(0, 100000) } })
  await go('env unicode', ['env', 'é', 'K'], { env: { é: 'ü€', K: 'line1\nline2' } })
  throwing('env nul value', () => cp.spawn(kid, [], { env: { A: 'a\0' } }))
  throwing('env nul name', () => cp.spawn(kid, [], { env: { 'a\0': 'a' } }))
  delete process.env.SPAWN_IN_PAGE_MARK
  await go('env deleted', ['env', 'SPAWN_IN_PAGE_MARK'])
  sync('env sync', () => cp.spawnSync(kid, ['env', 'A'], { env: { A: 'sync' }, encoding: 'utf8' }))
  await exec('env exec', (cb) => cp.exec('echo "<$A>"', { env: { A: 'from exec' } }, cb))

}
