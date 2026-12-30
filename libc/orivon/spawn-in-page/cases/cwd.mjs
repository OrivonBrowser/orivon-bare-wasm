// covers: s:cwd
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, fs, path, kid, dir } = h
  const t = tools(h)
  const { say, go, throwing, exec, sync } = t
  await fs.promises.mkdir(path.join(dir, 'sub dir'), { recursive: true })
  await fs.promises.writeFile(path.join(dir, 'here.txt'), 'top\n')
  await fs.promises.writeFile(path.join(dir, 'sub dir', 'here.txt'), 'inside\n')
  await go('cwd dir', ['cwd'], { cwd: dir })
  await go('cwd spaced', ['cwd'], { cwd: path.join(dir, 'sub dir') })
  await go('cwd slash', ['cwd'], { cwd: dir + '/sub dir/' })
  await go('cwd dots', ['cwd'], { cwd: dir + '/sub dir/..' })
  await go('cwd URL', ['cwd'], { cwd: new URL('file://' + encodeURI(dir + '/sub dir')) })
  const inherited = await t.watch(cp.spawn(kid, ['cwd'], { cwd: null }))
  say('cwd null is the parent\'s', inherited.stdout.split('\n')[0] === process.cwd(), inherited.events)
  await go('cwd missing', ['cwd'], { cwd: dir + '/nope' })
  await go('cwd a file', ['cwd'], { cwd: dir + '/here.txt' })
  await go('cwd empty', ['say', 'ran'], { cwd: '' })
  throwing('cwd number', () => cp.spawn(kid, ['cwd'], { cwd: 5 }))
  throwing('cwd nul', () => cp.spawn(kid, ['cwd'], { cwd: 'a\0' }))
  throwing('cwd http URL', () => cp.spawn(kid, ['cwd'], { cwd: new URL('http://x/') }))
  await exec('cwd exec', (cb) => cp.execFile(kid, ['cwd'], { cwd: path.join(dir, 'sub dir') }, cb))
  sync('cwd sync', () => cp.execFileSync(kid, ['cwd'], { cwd: path.join(dir, 'sub dir'), encoding: 'utf8' }))
  sync('cwd sync missing', () => cp.spawnSync(kid, ['cwd'], { cwd: dir + '/nope' }))

}
