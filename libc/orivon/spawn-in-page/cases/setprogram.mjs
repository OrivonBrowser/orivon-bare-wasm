// tab only: setProgram, startProgram and prepareProgram, held to the README of the host's child-process.
// covers:
export default async function (h) {
  const { cp, fs, path, dir, programs } = h
  const { setProgram, startProgram, prepareProgram } = programs
  const check = (name, good, got) => h.out(good ? `ok ${name}` : `BAD ${name}: ${JSON.stringify(got)?.slice(0, 500)}`)
  const hex = async (url) => [...new Uint8Array(await crypto.subtle.digest('SHA-256', await (await fetch(url)).arrayBuffer()))].map((b) => b.toString(16).padStart(2, '0')).join('')
  const sha256 = await hex('/kid.wasm')
  const ran = (child) => new Promise((resolve) => {
    const r = { events: [], out: '', err: '' }
    const t = setTimeout(() => { r.hang = true; child.kill('SIGKILL'); resolve(r) }, 30000)
    child.on('spawn', () => r.events.push('spawn'))
    child.on('exit', (c, s) => r.events.push(`exit ${c} ${s}`))
    child.on('error', (e) => { r.events.push(`error ${e.code}`); r.error = e.message })
    child.on('close', (c) => { r.events.push(`close ${c}`); clearTimeout(t); resolve(r) })
    child.stdout?.on('data', (d) => { r.out += d })
    child.stderr?.on('data', (d) => { r.err += d })
    child.stdin?.end()
  })
  const tried = async (make) => { try { return await ran(make()) } catch (e) { return { threw: e.code ?? e.message, events: [] } } }
  const execd = (line, options = {}) => new Promise((resolve) => { try { cp.exec(line, options, (e, out, err) => resolve({ code: e?.code ?? 0, out, err })) } catch (e) { resolve({ threw: e.code ?? e.message }) } })
  let threw
  try { startProgram('mytool', []) } catch (e) { threw = e.code }
  check('startProgram of an unset name throws', threw === 'ERR_INVALID_STATE', threw)
  setProgram('mytool', { url: '/kid.wasm', sha256, env: { FROM: 'program', BOTH: 'program' }, files: [{ path: '/usr/lib/mytool/data', url: '/d/hello.txt', sha256: await hex('/d/hello.txt') }, { path: '/usr/bin/helper.sh', url: '/d/prog.mytool', sha256: await hex('/d/prog.mytool') }] })
  await prepareProgram('mytool')
  check('prepareProgram', true)
  let r = await tried(() => cp.spawn('mytool', ['say', 'a']))
  check('by name', r.out === 'a' && r.events.join() === 'spawn,exit 0 null,close 0', r)
  r = await tried(() => cp.spawn('/usr/bin/mytool', ['say', 'b']))
  check('by path', r.out === 'b', r)
  r = await tried(() => startProgram('mytool', ['say', 'c']))
  check('startProgram', r.out === 'c', r)
  r = await tried(() => cp.spawn('/usr/bin/env', ['mytool', 'say', 'd']))
  check('behind env', r.out === 'd', r)
  r = await tried(() => cp.execFile('mytool', ['say', 'e']))
  check('execFile', r.out === 'e', r)
  let x = await execd('mytool say f')
  check('exec line', x.out === 'f', x)
  x = await execd('mytool say f | tr a-z A-Z')
  check('exec pipeline', x.out === 'F', x)
  r = await tried(() => cp.spawn('mytool', ['env', 'FROM', 'BOTH', 'MINE'], { env: { BOTH: 'caller', MINE: 'm' } }))
  check('env under the caller', r.out === 'FROM=program\nBOTH=caller\nMINE=m\n', r)
  r = await tried(() => cp.spawn('mytool', ['read', '/usr/lib/mytool/data'], {}))
  check('its files', r.out.includes('[hello from a file ]'), r)
  r = await tried(() => cp.spawn('mytool', ['self']))
  check('/proc/self/exe and starting itself', r.out.startsWith('/usr/bin/mytool\nagain status=0\n'), r)
  r = await tried(() => cp.spawn('mytool', ['argv0'], { argv0: 'zz' }))
  check('argv0', r.out === 'zz\n', r)
  r = await tried(() => cp.spawn('mytool', ['cwd'], { cwd: dir }))
  check('cwd', r.out === `${dir}\n`, r)
  r = await tried(() => cp.spawn('mytool', ['cwd'], { cwd: `${dir}/none` }))
  check('a cwd of the app that is not there is made for a program in the page', r.out === `${dir}/none\n`, r)
  r = await tried(() => cp.spawn('mytool', ['sleep', '20000'], { timeout: 1000 }))
  check('timeout', r.events.at(-1) === 'close null', r)
  await fs.promises.writeFile(path.join(dir, 'run.sh'), '#!/usr/bin/env mytool\n', { mode: 0o755 })
  await fs.promises.writeFile(path.join(dir, 'run2'), '#!/usr/bin/mytool args\n', { mode: 0o755 })
  r = await tried(() => cp.spawn(path.join(dir, 'run.sh'), []))
  check('a script of the app naming it', r.out === 'kid\n', r)
  r = await tried(() => cp.spawn(path.join(dir, 'run2'), ['x']))
  check('a script naming it with an argument', r.out.includes('['), r)
  r = await tried(() => cp.spawn('helper.sh', [], { env: { PATH: '/usr/bin' } }))
  check('a script among its files, by name', r.out === 'kid\n', r)
  threw = undefined
  try { cp.spawnSync('mytool', ['say']) } catch (e) { threw = e.message }
  check('spawnSync refused by name', /mytool|inPage/.test(threw ?? ''), threw)
  threw = undefined
  try { cp.execSync('mytool say q', { stdio: 'pipe' }) } catch (e) { threw = e.status }
  check('execSync of a line does not know it', threw !== undefined, threw)
  threw = undefined
  try { setProgram('mytool', { url: '/d/plain-kid', sha256: 'a'.repeat(64) }) } catch (e) { threw = e.code ?? e.message }
  check('another program under the name is refused', threw !== undefined, threw)
  threw = undefined
  try { setProgram('other', { url: '/d/plain-kid', sha256: 'a'.repeat(64), path: '/usr/bin/mytool' }) } catch (e) { threw = e.code ?? e.message }
  check('another program under the path is refused', threw !== undefined, threw)
  threw = undefined
  try { setProgram('mytool', { url: '/kid.wasm', sha256, files: [] }) } catch (e) { threw = e.code ?? e.message }
  r = await tried(() => cp.spawn('mytool', ['read', '/usr/lib/mytool/data']))
  check('the same bytes again take the new files', threw === undefined && r.out.includes('open ENOENT'), [threw, r])
  for (const [name, bad] of [['sockets', { sockets: [{ path: '/a', port: new MessageChannel().port1 }] }], ['devices', { devices: [{ path: '/dev/input/event0', port: new MessageChannel().port1 }] }], ['no sum', { sha256: undefined }]]) {
    threw = undefined
    try { setProgram('z' + name, { url: '/kid.wasm', sha256, ...bad }) } catch (e) { threw = e.code ?? e.message }
    check(`refused: ${name}`, threw !== undefined, threw)
  }
  setProgram('bad', { url: '/kid.wasm', sha256: '0'.repeat(64) })
  r = await tried(() => cp.spawn('bad', ['say']))
  check('a wrong sum: the start fails', r.events.join() === 'error ENOENT,close -2', r)
  threw = undefined
  try { await prepareProgram('bad') } catch (e) { threw = e.message }
  check('prepareProgram rejects', threw !== undefined, threw)

  setProgram('node', { url: '/kid.wasm', sha256 })
  r = await tried(() => cp.spawn('node', ['say', 'n']))
  check('node by name', r.out === 'n', r)
  r = await tried(() => cp.spawn(process.execPath, ['say', 'm']))
  check('process.execPath', r.out === 'm', [process.execPath, r])
  r = await tried(() => cp.spawn('node', ['argv0']))
  check('node argv0', r.out === 'node\n', r)
  const got = []
  r = await tried(() => { const c = cp.fork(`${dir}/chan.js`, ['q'], { silent: true }); c.on('message', (m) => got.push(m)); c.send({ hello: 1 }); return c })
  check('fork with a channel of JSON lines', r.out === 'channel=1 argc=3\ngot {"hello":1}\n' && JSON.stringify(got) === '[{"reply":1}]', [got, r])
  r = await tried(() => cp.spawn('npm-like', []))
  check('a name nobody set is ENOENT', r.events.join() === 'error ENOENT,close -2', r)
}
