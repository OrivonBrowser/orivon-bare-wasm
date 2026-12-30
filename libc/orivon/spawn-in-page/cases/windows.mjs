// covers: s:windowsHide s:windowsVerbatimArguments
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { go, exec, sync, throwing } = t
  for (const [name, value] of [['windowsHide', true], ['windowsHide', false], ['windowsVerbatimArguments', true], ['windowsVerbatimArguments', false]]) {
    await go(`${name} ${value}`, ['args', 'a b', '"c"'], { [name]: value })
    sync(`${name} ${value} sync`, () => cp.spawnSync(kid, ['args', 'a  "b"'], { [name]: value, encoding: 'utf8' }))
    await exec(`${name} ${value} exec`, (cb) => cp.execFile(kid, ['args', 'a "b'], { [name]: value }, cb))
  }
  throwing('windowsHide string', () => cp.spawn(kid, ['say'], { windowsHide: 'yes' }))
  throwing('windowsVerbatimArguments string', () => cp.spawn(kid, ['say'], { windowsVerbatimArguments: 'yes' }))
}
