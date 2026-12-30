// covers: s:shell s:detached
// What a command line leaves running, by the shell a site has without shipping one.
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, fs, path, kid, dir } = h
  const t = tools(h)
  const { say, text, sleep } = t
  const line = async (what, script, slow = 1500, options = {}) => {
    const from = Date.now()
    const at = []
    const child = cp.spawn('sh', ['-c', script], options)
    const mark = (name) => at.push(`${name} ${Date.now() - from < slow ? 'at once' : 'later'}`)
    child.on('exit', (code, signal) => mark(`exit ${code} ${signal}`))
    const r = await t.within(what, t.watch(child), 30000)
    mark('close')
    say(what, at, text(r?.stdout), text(r?.stderr))
  }
  await line('a job', '(sleep 2; echo late) & echo first')
  await line('its status', 'sleep 2 & exit 6')
  await line('a job elsewhere', `(sleep 2; echo late > ${path.join(dir, 'job')}) > /dev/null 2>&1 & echo first`)
  await sleep(3000)
  say('it went on', text(fs.readFileSync(path.join(dir, 'job'), 'utf8')))
  await line('two jobs', '(sleep 1; echo one) & (sleep 2; echo two) & echo first', 900)
  await line('waited for', '(sleep 2; echo late) & echo first; wait; echo last', 0)
  await line('a program of the app', `${kid} orphan 2000; echo next`)
  await line('a program beside the line', `${kid} sleep 2000 & echo next`)
  await line('a program in $( )', `x=$(${kid} orphan 2000); echo "[$x]"`, 0)
  await line('a shell of its own', 'sh -c "(sleep 2; echo late) & echo inner"; echo next')
  await line('a pipe', '(sleep 2; echo late) | cat; echo next', 0)
  const child = cp.spawn('sh', ['-c', `${kid} sleep 30000 & (sleep 30; echo never) & echo up`], { detached: true })
  const done = t.watch(child)
  await new Promise((resolve) => child.on('exit', resolve))
  say('killed by its group', process.kill(-child.pid, 'SIGTERM'), t.brief(await t.within('group', done, 8000)))
  await t.exec('exec', (cb) => cp.exec('(sleep 1; echo late) & echo now', cb))
  t.sync('execSync', () => cp.execSync('(sleep 1; echo late) & echo now', { encoding: 'utf8' }))
}
