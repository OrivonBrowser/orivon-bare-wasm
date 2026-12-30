// covers: s:stdio s:env s:cwd s:detached
// The ways three real kinds of program use these calls: a script runner (npm's), a promise wrapper around tools (build tools,
// linters) and a background service with a log and a pid file (dev servers).
import { tools } from './lib.mjs'
import { promisify } from 'node:util'
import { once } from 'node:events'
export default async function (h) {
  const { cp, fs, path, kid, dir } = h
  const t = tools(h)
  const { say, shape } = t
  const exec = promisify(cp.exec)
  const execFile = promisify(cp.execFile)
  const tried = async (what, call) => { try { const v = await call(); say(what, v) } catch (e) { say(what, 'rejected', shape(e), e.stdout ?? '-', e.stderr ?? '-', String(e.message).split('\n')[0]) } }
  await tried('p exec', () => exec(`${kid} say out err`))
  await tried('p execFile', () => execFile(kid, ['say', 'out', 'err']))
  await tried('p exec fails', () => exec(`${kid} exit 3`))
  await tried('p execFile fails', () => execFile(kid, ['exit', '4']))
  await tried('p execFile missing', () => execFile('no-such-tool-zz', ['--version']))
  const running = exec(`${kid} say x`)
  say('promise has child', typeof running.child?.pid, typeof running.child?.stdout?.on)
  await running
  await tried('p all', () => Promise.all([1, 2, 3, 4, 5].map((n) => execFile(kid, ['say', String(n)]))).then((all) => all.map((x) => x.stdout).join('')))

  // The script runner: a shell line with an environment of its own, its output passed on, its end waited for with once().
  const env = { ...process.env, npm_lifecycle_event: 'build', PATH: `${dir}/bin:${process.env.PATH}` }
  await fs.promises.mkdir(path.join(dir, 'bin'), { recursive: true })
  await fs.promises.writeFile(path.join(dir, 'bin', 'mytool'), '#!/bin/sh\necho "mytool $npm_lifecycle_event $# $*"\n', { mode: 0o755 })
  const c = cp.spawn('sh', ['-c', 'mytool a "b c" && echo done && false || echo failed; exit 2'], { cwd: dir, env })
  let out = ''
  c.stdout.on('data', (d) => { out += d })
  const forward = (signal) => c.kill(signal)
  process.on('SIGINT', forward)
  const [code, signal] = await once(c, 'close')
  process.removeListener('SIGINT', forward)
  say('script', out, code, signal)

  // The service: output to a log, detached and unref'd, found again by its pid file, ended with kill.
  const log = path.join(dir, 'service.log')
  const fd = fs.openSync(log, 'a')
  const service = cp.spawn(kid, ['sleep', '20000', 'ready'], { detached: true, stdio: ['ignore', fd, fd] })
  service.unref()
  fs.closeSync(fd)
  await fs.promises.writeFile(path.join(dir, 'service.pid'), String(service.pid))
  for (let i = 0; i < 200 && !(await fs.promises.readFile(log, 'utf8')).includes('ready'); i++) await t.sleep(50)
  say('log', await fs.promises.readFile(log, 'utf8'))
  const pid = Number(await fs.promises.readFile(path.join(dir, 'service.pid'), 'utf8'))
  say('alive', process.kill(pid, 0))
  say('stop', process.kill(pid, 'SIGTERM'))
  for (let i = 0; i < 100; i++) { try { process.kill(pid, 0) } catch (e) { say('gone', e.code); break } await t.sleep(50) }
  say('log after', await fs.promises.readFile(log, 'utf8'))
}
