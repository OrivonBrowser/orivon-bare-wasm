// covers: s:killSignal s:detached
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, kid } = h
  const t = tools(h)
  const { say, go, shape } = t
  for (const name of ['SIGHUP', 'SIGINT', 'SIGQUIT', 'SIGILL', 'SIGTRAP', 'SIGABRT', 'SIGBUS', 'SIGFPE', 'SIGKILL', 'SIGUSR1', 'SIGSEGV', 'SIGUSR2', 'SIGPIPE', 'SIGALRM', 'SIGTERM', 'SIGXCPU', 'SIGXFSZ', 'SIGVTALRM', 'SIGPROF', 'SIGWINCH', 'SIGIO', 'SIGPWR', 'SIGSYS', 'SIGCHLD', 'SIGURG', 'SIGCONT']) {
    const ignored = ['SIGWINCH', 'SIGCHLD', 'SIGURG', 'SIGCONT'].includes(name)
    await go(`kill default ${name}`, ['sleep', ignored ? '600' : '5000', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => say(`kill ${name} returned`, child.kill(name), child.killed, child.signalCode)) })
  }
  for (const name of ['SIGHUP', 'SIGINT', 'SIGQUIT', 'SIGUSR1', 'SIGUSR2', 'SIGPIPE', 'SIGALRM', 'SIGTERM', 'SIGWINCH', 'SIGCHLD', 'SIGXCPU', 'SIGPROF', 'SIGSYS', 'SIGIO', 'SIGPWR']) {
    await go(`kill trapped ${name}`, ['trap'], {}, { give: (child) => t.printed(child, 'ready').then(() => child.kill(name)) })
  }
  await go('kill number', ['sleep', '5000', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => say(child.kill(10))) })
  await go('kill none', ['sleep', '5000', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => say(child.kill())) })
  await go('kill zero', ['sleep', '300', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => say('kill 0', child.kill(0), child.killed)) })
  await go('kill unknown', ['sleep', '300', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => { try { child.kill('SIGNOPE') } catch (e) { say('unknown threw', e.code) } try { child.kill(999) } catch (e) { say('999 threw', e.code) } }) })
  const c = cp.spawn(kid, ['say', 'x'])
  await t.watch(c)
  say('kill after exit', c.kill(), c.kill('SIGKILL'), c.kill(0), c.killed, c.exitCode, c.signalCode)
  try { process.kill(c.pid, 0); say('pid after exit alive') } catch (e) { say('pid after exit', e.code) }
  await go('process.kill', ['sleep', '5000', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => { say('probe', process.kill(child.pid, 0)); say('process.kill', process.kill(child.pid, 'SIGINT')) }) })
  // Which of two sent at once the program sees first is a race on Linux too.
  const twice = await t.within('two kills', t.watch(cp.spawn(kid, ['trap']), (child) => t.printed(child, 'ready').then(() => { say(child.kill('SIGUSR1'), child.kill('SIGUSR2')) })))
  say('two kills', twice?.events, /^ready\ngot=1[02]\n$/.test(twice?.stdout))
  const who = await t.watch(cp.spawn(kid, ['setsid']))
  say('setsid in an attached child', who.stdout)
  const alone = await t.watch(cp.spawn(kid, ['setsid'], { detached: true }))
  say('setsid in a detached child', alone.stdout)
  await go('kill on spawn', ['sleep', '5000'], {}, { give: (child) => child.on('spawn', () => child.kill()) })
  await go('kill before spawn', ['sleep', '5000'], {}, { give: (child) => say('pid number', typeof child.pid, child.kill()) })

  // Groups.
  const facts = async (what, options) => { const r = await t.watch(cp.spawn(kid, ['group'], options)); say(what, r.stdout.trim()) }
  await facts('attached', {})
  await facts('detached', { detached: true })
  await facts('detached false', { detached: false })
  await facts('detached undefined', { detached: undefined })
  await go('detached family group kill', ['family', '5000'], { detached: true }, { give: (child) => t.printed(child, 'ready').then(() => { say('group probe', process.kill(-child.pid, 0)); say('group kill', process.kill(-child.pid, 'SIGTERM')) }) })
  await go('detached family single kill', ['family', '700'], { detached: true }, { give: (child) => t.printed(child, 'ready').then(() => child.kill()) })
  await go('attached group kill', ['sleep', '400', 'r'], {}, { give: (child) => t.printed(child, 'ready').then(() => { try { process.kill(-child.pid, 'SIGTERM'); say('attached -pid killed') } catch (e) { say('attached -pid', e.code) } }) })
  await go('orphan holds streams', ['orphan', '800'], {})
  await go('detached orphan', ['orphan', '800'], { detached: true })
  await go('group of the dead leader', ['orphan', '5000'], { detached: true }, { give: (child) => child.on('exit', () => { try { say('leader gone, group kill', process.kill(-child.pid, 'SIGTERM')) } catch (e) { say('leader gone', e.code) } }) })
  await go('detached ignore', ['sleep', '200'], { detached: true, stdio: 'ignore' })
  const d = cp.spawn(kid, ['say', 'x'], { detached: true })
  await t.watch(d)
  try { process.kill(-d.pid, 0); say('empty group alive') } catch (e) { say('empty group', e.code) }
  await go('detached timeout', ['sleep', '5000'], { detached: true, timeout: 200 })
}
