// covers: s:child.ref() s:child.unref()
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, fs, path, kid, dir } = h
  const t = tools(h)
  const { say } = t
  // A script that starts a program and does with it what argv says; how long it takes tells whether the program held it.
  await fs.promises.writeFile(path.join(dir, 'parent.js'), `
const cp = require('child_process')
const [kid, how, stdio] = process.argv.slice(2)
const c = cp.spawn(kid, ['sleep', '6000'], stdio === 'pipe' ? {} : { stdio: 'ignore' })
c.on('exit', () => console.log('child exit'))
if (how === 'unref') c.unref()
if (how === 'unref-ref') { c.unref(); c.ref() }
if (how === 'ref') { c.ref() }
if (how === 'unref-all') { c.unref(); c.stdin.unref(); c.stdout.unref(); c.stderr.unref() }
if (how === 'unref-streams') { c.stdin.unref(); c.stdout.unref(); c.stderr.unref() }
if (how === 'unref-later') setTimeout(() => c.unref(), 300)
if (how === 'unref-busy') { c.unref(); setTimeout(() => console.log('timer'), 8000) }
process.on('exit', () => console.log('script ends'))
`)
  for (const [how, stdio] of [['none', 'ignore'], ['unref', 'ignore'], ['unref-ref', 'ignore'], ['ref', 'ignore'], ['unref-later', 'ignore'], ['unref-busy', 'ignore'], ['unref', 'pipe'], ['unref-all', 'pipe'], ['unref-streams', 'pipe']]) {
    const what = `${how} ${stdio}`
    const from = Date.now()
    const r = await t.within(what, t.watch(cp.spawn('node', [path.join(dir, 'parent.js'), kid, how, stdio])))
    const took = Date.now() - from
    // Whether Node still delivers the exit of an unref'd child is a race with its pipes' end.
    say(what, how === 'unref' && stdio === 'pipe' ? r?.stdout.replace('child exit\n', '') : r?.stdout, (r?.stderr ?? '').slice(0, 600), r?.events.join('|'), took < 4500 ? 'left before the program' : 'stayed')
  }
}
