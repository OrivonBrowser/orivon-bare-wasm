// covers: s:detached s:timeout s:maxBuffer s:shell
// What a program that ends leaves running: it goes on, holds the streams, and is ended by its group.
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, fs, path, dir, kid, sh: shell } = h
  const t = tools(h)
  const { say, sleep, text } = t
  const file = (name) => path.join(dir, name)
  const sh = (line, options) => cp.spawn(shell, ['-c', line], options)
  /** The events with whether each came before the program left behind was through (`slow` ms). */
  async function timed (what, child, slow, give) {
    const from = Date.now()
    const at = []
    const mark = (name) => { at.push(`${name} ${Date.now() - from < slow ? 'at once' : 'later'}`) }
    child.on('exit', (code, signal) => mark(`exit ${code} ${signal}`))
    child.stdout?.on('end', () => mark('stdout end'))
    child.stderr?.on('end', () => mark('stderr end'))
    const r = await t.within(what, t.watch(child, give), 30000)
    if (r === undefined) { child.kill('SIGKILL'); return }
    mark('close')
    say(what, at.filter((one) => !one.startsWith('std')).join(' | '), at.filter((one) => one.startsWith('std')).sort().join(' | '), 'out=' + text(r.stdout), 'err=' + text(r.stderr))
  }
  const gone = async (name, ms = 8000) => { for (let i = 0; i < ms / 50; i++) { let text = ''; try { text = fs.readFileSync(file(name), 'utf8') } catch {} if (text !== '') return text; await sleep(50) } return 'never' }

  await timed('holds stdout', sh('(sleep 2; echo late) & echo first'), 1500)
  await timed('holds stderr', sh('(sleep 2; echo late >&2) >&- & echo first'), 1500)
  await timed('exit code', sh('(sleep 2; echo late) & exit 7'), 1500)
  await timed('holds nothing', sh('(sleep 2; echo late > ' + file('nothing') + ') < /dev/null > /dev/null 2>&1 & echo first'), 1500)
  say('it goes on', text(await gone('nothing')))
  await timed('stdio ignore', sh('(sleep 2; echo late > ' + file('ignored') + ') & exit 3', { stdio: 'ignore' }), 1500)
  say('it goes on', text(await gone('ignored')))
  await timed('closes stdout itself', sh('exec 1>&-; sleep 2; echo err >&2'), 1500)
  await timed('nohup', sh('nohup sh -c "sleep 2; echo from nohup" 2> /dev/null & echo first'), 1500)
  await timed('three deep', sh('sh -c "sh -c \\"sleep 2; echo third\\" & echo second" & wait; echo first'), 1500)
  await timed('first part of a pipeline ends', sh('echo a | (sleep 2; cat; echo b)'), 1500)
  // Its input ends with the program: Node closes the pipe then.
  await timed('reads stdin', sh('exec 4<&0; (cat <&4; echo end of input) & sleep 1; exit 0'), 800, (child) => { child.stdin.on('error', () => {}); child.stdin.write('typed\n') })
  await timed('a lot, late', sh('(sleep 2; head -c 3000000 /dev/zero | tr "\\0" x) & echo'), 1500)

  for (const [what, signal] of [['SIGKILL', 'SIGKILL'], ['SIGTERM', 'SIGTERM']]) {
    const child = sh('(sleep 2; echo left) & echo up; sleep 20; echo never')
    await timed(`the program killed, ${what}`, child, 1500, () => { void t.printed(child, 'up').then(() => { child.kill(signal) }) })
  }

  // Descriptor 3, and a file in the place of a pipe.
  {
    const child = sh('(sleep 2; echo three >&3) > /dev/null 2>&1 & exit 5', { stdio: ['pipe', 'pipe', 'pipe', 'pipe'] })
    let three = ''
    child.stdio[3].on('data', (c) => { three += c })
    await timed('holds descriptor 3', child, 1500)
    say('descriptor 3', text(three))
    const fd = fs.openSync(file('log'), 'w')
    const other = sh('(sleep 2; echo late; echo end > ' + file('done') + ') & echo first', { stdio: ['ignore', fd, fd] })
    fs.closeSync(fd)
    await timed('writes to a file', other, 1500)
    await gone('done')
    await sleep(300)
    say('the file', text(fs.readFileSync(file('log'), 'utf8')))
  }

  // The group.
  {
    const child = sh('(sleep 30; echo never) & echo up', { detached: true })
    const done = t.watch(child)
    await new Promise((resolve) => child.on('exit', resolve))
    say('after exit', child.exitCode, child.kill(), child.killed, process.kill(-child.pid, 0))
    say('its group', process.kill(-child.pid, 'SIGTERM'))
    say('ended', t.brief(await t.within('group', done, 8000)))
    let error
    for (let i = 0; i < 100 && error === undefined; i++) { try { process.kill(-child.pid, 0); await sleep(50) } catch (e) { error = e } }
    say('no group', error?.code, error?.syscall)
  }
  {
    const child = sh('(trap "echo got it; exit 0" TERM; echo up; while :; do sleep 0.1; done) & exit 0', { detached: true })
    const done = t.watch(child)
    await Promise.all([t.printed(child, 'up'), new Promise((resolve) => child.on('exit', resolve))])
    process.kill(-child.pid)
    const r = await t.within('handled', done, 8000)
    // The shell may say `Terminated` of the sleep that the signal ended with it.
    say('handled', r?.events, r?.stdout)
  }
  {
    const child = sh('sleep 30 & sleep 30 & echo up; wait', { detached: true })
    const done = t.watch(child)
    await t.printed(child, 'up')
    process.kill(-child.pid, 'SIGKILL')
    say('group killed', t.brief(await t.within('group killed', done, 8000)))
  }

  // exec and the synchronous ones wait for the streams, and a time limit does not.
  const timeIt = async (what, run, limit) => { const from = Date.now(); await run(); say(what, 'took', Date.now() - from < limit ? 'less' : 'more') }
  await timeIt('exec', () => t.exec('exec', (cb) => cp.exec('(sleep 2; echo late) & echo now', { shell }, cb)), 1500)
  await timeIt('exec limit', () => t.exec('exec limit', (cb) => cp.exec('sleep 20 & echo now; sleep 20', { timeout: 4000, shell }, cb)), 15000)
  await timeIt('exec buffer', () => t.exec('exec buffer', (cb) => cp.exec('(sleep 20; echo) & head -c 5000 /dev/zero | tr "\\0" x; sleep 20', { maxBuffer: 1000, shell }, cb)), 8000)
  await timeIt('execSync', async () => { t.sync('execSync', () => cp.execSync('(sleep 2; echo late) & echo now', { encoding: 'utf8', shell })) }, 1500)
  await timeIt('spawnSync limit', async () => { t.sync('spawnSync limit', () => cp.spawnSync(shell, ['-c', 'sleep 20 & echo now; sleep 20'], { timeout: 4000, encoding: 'utf8' })) }, 15000)

  // Nobody reads any more: the next write is told so.
  for (const name of ['stdout', 'stderr']) {
    const child = cp.spawn(kid, ['out', '100000000000', name === 'stdout' ? '1' : '2'])
    const done = t.watch(child)
    child[name].once('data', () => { child[name].destroy() })
    const r = await t.within(`${name} destroyed`, done, 8000)
    // A socket pair's end that closes with bytes unread says ECONNRESET, one with none EPIPE: it ends by one or the other.
    say(`${name} destroyed`, r === undefined ? 'HANG' : 'it ended')
    if (r === undefined) child.kill('SIGKILL')
  }
  {
    const child = sh('trap "" PIPE; sleep 1; echo x; echo "status $?" >&2')
    child.stdout.destroy()
    const r = await t.within('ignored', t.watch(child), 8000)
    say('SIGPIPE ignored', r?.events, r?.stderr.includes('status 0') ? 'wrote' : 'failed')
  }
}
