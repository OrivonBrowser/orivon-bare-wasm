// tab only: inPage is no option of Node's. What the README of the host's child-process says of it, held to the letter.
// covers:
export default async function (h) {
  const { cp } = h
  const check = (name, good, got) => h.out(good ? `ok ${name}` : `BAD ${name}: ${JSON.stringify(got, (k, v) => v instanceof Uint8Array ? `bytes ${v.length}` : v)?.slice(0, 500)}`)
  const get = async (url) => new Uint8Array(await (await fetch(url)).arrayBuffer())
  const hex = async (bytes) => [...new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))].map((b) => b.toString(16).padStart(2, '0')).join('')
  const sumOf = async (url) => await hex(await get(url))
  const KID = await sumOf('/kid.wasm')
  const run = (args, inPage, more = {}, command = '/kid.wasm') => new Promise((resolve) => {
    const r = { events: [], out: '', err: '', loaded: [], heard: [] }
    let child
    try { child = cp.spawn(command, args, { inPage: { sha256: KID, ...inPage }, ...more }) } catch (e) { resolve({ threw: e.code ?? e.message }); return }
    const t = setTimeout(() => { r.hang = true; child.kill('SIGKILL'); resolve(r) }, 40000)
    child.on('spawn', () => r.events.push('spawn'))
    child.on('exit', (c, s) => r.events.push(`exit ${c} ${s}`))
    child.on('error', (e) => { r.events.push(`error ${e.code}`); r.error = e.message })
    child.on('loading', (e) => r.loaded.push(e.loaded))
    for (const name of ['listening', 'unlistening', 'refused']) child.on(name, (e) => r.heard.push([name, e]))
    child.on('close', (c) => { r.events.push(`close ${c}`); r.status = c; clearTimeout(t); resolve(r) })
    child.stdout?.on('data', (d) => { r.out += d })
    child.stderr?.on('data', (d) => { r.err += d })
    child.stdin?.end()
  })
  const brief = (r) => ({ threw: r.threw, events: r.events?.join('|'), out: r.out?.slice(0, 300), err: r.err?.slice(0, 300), error: r.error, hang: r.hang })
  const ran = (r, out) => r.status === 0 && r.out === out && r.events.join('|') === 'spawn|exit 0 null|close 0'

  // The program: its sum, a list of parts, sums of pieces, a gzip copy.
  let r = await run(['say', 'hi'], {})
  check('plain', ran(r, 'hi'), brief(r))
  r = await run(['say', 'hi'], { sha256: '0'.repeat(64) })
  check('wrong sum: ENOENT then close, nothing run', r.events?.join('|') === 'error ENOENT|close -2' && r.out === '', brief(r))
  r = await run(['say', 'hi'], { url: '/kid.wasm' }, {}, '/named-otherwise')
  check('url apart from the command', ran(r, 'hi'), brief(r))
  r = await run(['say', 'hi'], { url: '/d/nothing.wasm' })
  check('url that is not there: ENOENT', r.events?.[0] === 'error ENOENT' && r.out === '', brief(r))
  r = await run(['say', 'hi'], { url: ['/d/kid.part0', '/d/kid.part1'] })
  check('program in two parts', ran(r, 'hi'), brief(r))
  r = await run(['say', 'hi'], { url: ['/d/kid.part1', '/d/kid.part0'] })
  check('parts the wrong way round refused', r.events?.[0] === 'error ENOENT' && r.out === '', brief(r))
  const kid = await get('/kid.wasm')
  const size = 50000
  const list = []
  for (let at = 0; at < kid.length; at += size) list.push(await hex(kid.subarray(at, at + size)))
  r = await run(['say', 'hi'], { sums: { length: kid.length, size, sha256: list } })
  check('sums', ran(r, 'hi'), brief(r))
  r = await run(['say', 'hi'], { sha256: '1'.repeat(64), sums: { length: kid.length, size, sha256: list } })
  check('sums decide, sha256 only names', ran(r, 'hi'), brief(r))
  const bad = [...list]; bad[bad.length - 1] = '2'.repeat(64)
  r = await run(['say', 'hi'], { sums: { length: kid.length, size, sha256: bad } })
  check('a wrong last piece refused', r.events?.[0] === 'error ENOENT' && r.out === '', brief(r))
  r = await run(['say', 'hi'], { sums: { length: kid.length + 1, size, sha256: list } })
  check('a wrong length refused', r.events?.[0] === 'error ENOENT' && r.out === '', brief(r))
  for (const [name, inPage] of [['sums short list', { sums: { length: kid.length, size, sha256: list.slice(1) } }], ['sha256 upper case', { sha256: KID.toUpperCase() }], ['no sha256', { sha256: undefined }], ['gzipOnly without gzip', { gzipOnly: true }],
    ['url of another origin', { url: 'https://example.com/x.wasm' }], ['path outside /usr', { path: '/bin/x' }], ['files not a list', { files: {} }]]) {
    r = await run(['say'], inPage)
    check(`refused at the call: ${name}`, r.threw === 'ERR_INVALID_ARG_VALUE' || r.threw === 'ERR_INVALID_ARG_TYPE', brief(r))
  }
  r = await run(['say', 'hi'], { sha256: KID, url: '/d/only.gzc', gzip: '/d/kid.gzc', gzipOnly: true })
  check('gzipOnly: only the copy is asked for', ran(r, 'hi'), brief(r))
  r = await run(['say', 'hi'], { gzip: '/d/kid.gzc', url: '/d/plain-kid' })
  check('gzip copy where not compressed', ran(r, 'hi'), brief(r))

  // Files.
  const hello = { path: '/usr/share/x/hello.txt', url: '/d/hello.txt', sha256: await sumOf('/d/hello.txt') }
  const script = { path: '/usr/bin/s.sh', url: '/d/prog.sh', sha256: await sumOf('/d/prog.sh') }
  const own = { path: '/orivon/app/given/kid', url: '/kid.wasm', sha256: KID }
  r = await run(['stat', hello.path, script.path, own.path, '/usr/share/x'], { files: [hello, script, own] })
  const stats = r.out?.split('\n') ?? []
  check('text file 0644, its size', /^\/usr\/share\/x\/hello.txt -644 18 /.test(stats[0]), brief(r))
  check('script 0755', /^\/usr\/bin\/s.sh -755 /.test(stats[1]), brief(r))
  check('wasm 0755', / -755 /.test(stats[2] ?? ''), brief(r))
  check('folder made of the paths', /^\/usr\/share\/x d/.test(stats[3] ?? ''), brief(r))
  r = await run(['read', hello.path, own.path.replace('/kid', '/none')], { files: [hello, own] })
  check('read', r.out.startsWith(`${hello.path} 18 `) && r.out.includes('[hello from a file ]') && /none open ENOENT/.test(r.out), brief(r))
  r = await run(['ls', '/usr/share/x', '/usr/bin', '/orivon/app/given'], { files: [hello, script, own] })
  check('listed, beside the utilities of /usr/bin', /^\/usr\/share\/x: hello.txt\n\/usr\/bin: (.* )?s.sh( .*)?\n\/orivon\/app\/given: kid\n$/.test(r.out), brief(r))
  r = await run(['touch', hello.path], { files: [hello] })
  check('below /usr read-only', r.out === 'open-w EROFS\nunlink EROFS\nrename EROFS\nmkdir EEXIST\nlink EXDEV\ncreate EROFS\n' || /^open-w EROFS\nunlink EROFS\nrename EROFS\nmkdir EEXIST\nlink (EXDEV|EROFS)\ncreate EROFS\n$/.test(r.out), brief(r))
  r = await run(['touch', own.path], { files: [own] })
  check('below the app read-only', /^open-w (EROFS|EACCES)\nunlink (EROFS|EACCES)\nrename (EROFS|EACCES)\nmkdir EEXIST\nlink EXDEV\ncreate (EROFS|EACCES)\n$/.test(r.out), brief(r))
  r = await run(['exec', script.path], { files: [script] })
  check('a script of the files runs (no sh given: an errno)', r.status !== null && !r.hang && r.out.length > 0, brief(r))
  r = await run(['self'], { files: [], path: '/usr/bin/thekid' })
  check('path: /proc/self/exe and starting itself', r.out.startsWith('/usr/bin/thekid\nagain status=0\n'), brief(r))
  r = await run(['self'], {})
  check('no path: /proc/self/exe is the url path', /^\/kid.wasm\nagain status=0\n/.test(r.out), brief(r))
  r = await run(['exec', '/usr/bin/copy', 'say', 'via exec'], { files: [{ path: '/usr/bin/copy', url: '/kid.wasm', sha256: KID }] })
  check('exec of a shipped program', r.out === 'via exec', brief(r))
  r = await run(['read', hello.path], { files: [{ ...hello, sha256: '3'.repeat(64) }] })
  check('wrong file sum: the start is refused', r.events?.[0] === 'error ENOENT' && r.out === '', brief(r))
  for (const [name, files] of [['outside', [{ ...hello, path: '/etc/x' }]], ['tmp', [{ ...hello, path: '/tmp/x' }]], ['dot dot', [{ ...hello, path: '/usr/a/../b' }]], ['dot', [{ ...hello, path: '/usr/./b' }]], ['empty segment', [{ ...hello, path: '/usr//b' }]], ['twice', [hello, hello]], ['file in file', [hello, { ...hello, path: `${hello.path}/inner` }]], ['relative', [{ ...hello, path: 'usr/x' }]], ['orivon other', [{ ...hello, path: '/orivon/other' }]], ['nul', [{ ...hello, path: '/usr/a\0' }]]]) {
    r = await run(['say'], { files })
    check(`refused at the call: path ${name}`, r.threw !== undefined, brief(r))
  }

  // Later files (with a size), pieces, packs, archives.
  const big = await get('/d/blob.bin')
  const piece = 1 << 20
  const parts = []
  for (let i = 0; i * piece < big.length; i++) parts.push({ url: `/d/blob.${i}`, sha256: await hex(big.subarray(i * piece, (i + 1) * piece)) })
  const sumBlob = await hex(big)
  const sum31 = (b) => { let s = 0; for (const x of b) s = (Math.imul(s, 31) + x) >>> 0; return s }
  const want = `/usr/blob ${big.length} ${sum31(big)} [`
  r = await run(['stat', '/usr/blob'], { files: [{ path: '/usr/blob', url: '/d/never', sha256: sumBlob, size: big.length, mtime: 1000000000000 }] })
  check('later file is stat-ed with no request, its mtime', r.status === 0 && new RegExp(`^/usr/blob -644 ${big.length} 1000000000\\n$`).test(r.out), brief(r))
  r = await run(['stat', '/usr/blob'], { files: [{ path: '/usr/blob', url: '/d/never', sha256: sumBlob, size: big.length, executable: true }] })
  check('later file executable', / -755 /.test(r.out), brief(r))
  r = await run(['read', '/usr/blob'], { files: [{ path: '/usr/blob', url: '/d/blob.bin', sha256: sumBlob, size: big.length }] })
  check('later file read whole', r.out.startsWith(want), brief(r))
  r = await run(['read', '/usr/blob'], { files: [{ path: '/usr/blob', url: '/d/blob.bin', sha256: '4'.repeat(64), size: big.length }] })
  check('later file with a wrong sum: EIO', /\/usr\/blob (open|read) EIO/.test(r.out) && r.status === 0, brief(r))
  r = await run(['read', '/usr/blob'], { files: [{ path: '/usr/blob', url: '/d/blob.bin', sha256: sumBlob, size: big.length + 5 }] })
  check('later file with a wrong size: EIO', / EIO/.test(r.out), brief(r))
  r = await run(['read', '/usr/blob', '/usr/blob'], { files: [{ path: '/usr/blob', url: '/d/never', sha256: sumBlob, size: big.length }] })
  check('later file that cannot be fetched: EIO, again at the next open', (r.out.match(/EIO/g) ?? []).length === 2, brief(r))
  r = await run(['read', '/usr/blob'], { files: [{ path: '/usr/blob', sha256: sumBlob, size: big.length, pieces: { size: piece, parts } }] })
  check('pieces', r.out.startsWith(want), brief(r))
  const wrong = parts.map((p, i) => i === 1 ? { ...p, sha256: '5'.repeat(64) } : p)
  r = await run(['read', '/usr/blob'], { files: [{ path: '/usr/blob', sha256: sumBlob, size: big.length, pieces: { size: piece, parts: wrong } }] })
  check('a wrong piece: the first piece is given, then EIO', /read EIO after 1048576|open EIO/.test(r.out), brief(r))
  const pack = await get('/d/pack')
  const inPack = { path: '/usr/p/two', sha256: await hex(pack.subarray(6, 12)), size: 6, in: { pack: '/usr/pack', offset: 6 } }
  r = await run(['read', '/usr/p/two', '/usr/p/one'], { packs: [{ path: '/usr/pack', url: '/d/pack', sha256: await hex(pack), size: pack.length }], files: [inPack, { path: '/usr/p/one', sha256: await hex(pack.subarray(0, 6)), size: 6, in: { pack: '/usr/pack', offset: 0 } }] })
  check('pack', /two 6 \d+ \[second\]/.test(r.out) && /one 6 \d+ \[first \]/.test(r.out), brief(r))
  r = await run(['ls', '/usr/p', '/usr'], { packs: [{ path: '/usr/pack', url: '/d/pack', sha256: await hex(pack), size: pack.length }], files: [inPack] })
  check('a pack is not seen by the program', r.out.startsWith('/usr/p: two\n') && !/ pack( |\n)/.test(r.out), brief(r))
  r = await run(['say'], { files: [inPack] })
  check('a file in a pack that is not there is refused at the call', r.threw !== undefined, brief(r))
  const arch = await get('/d/arch')
  const archive = { url: '/d/arch', sha256: await hex(arch), files: [{ path: '/usr/a/first', offset: 0, size: 6 }, { path: '/usr/a/script', offset: 6, size: 9 }, { path: '/orivon/app/arch/mode', offset: 0, size: 6, mode: 0o700 }, { path: '/usr/a/empty', offset: 0, size: 0 }] }
  r = await run(['stat', '/usr/a/first', '/usr/a/script', '/orivon/app/arch/mode', '/usr/a/empty'], { archives: [archive] })
  const a = r.out.split('\n')
  check('archive modes', /first -644 6 /.test(a[0]) && /script -755 9 /.test(a[1]) && /mode -700 6 /.test(a[2]) && /empty -644 0 /.test(a[3]), brief(r))
  r = await run(['read', '/usr/a/first', '/usr/a/script'], { archives: [archive] })
  check('archive contents', /first 6 \d+ \[first \]/.test(r.out) && /script 9 \d+ \[#!\/bin\/sh\]/.test(r.out), brief(r))
  r = await run(['read', '/usr/a/first'], { archives: [{ ...archive, sha256: '6'.repeat(64) }] })
  check('wrong archive sum refused', r.events?.[0] === 'error ENOENT', brief(r))
  r = await run(['read', '/usr/a/first'], { archives: [{ ...archive, files: [{ path: '/usr/a/first', offset: arch.length - 2, size: 6 }] }] })
  check('archive entry past its end: refused or EIO, no garbage', r.events?.[0]?.startsWith('error') || / E[A-Z]+/.test(r.out), brief(r))
  const gzArch = await run(['read', '/usr/a/first'], { archives: [{ ...archive, url: '/d/arch.gzc', gzip: true }] })
  check('gzip archive', /first 6 \d+ \[first \]/.test(gzArch.out), brief(gzArch))
  r = await run(['read', '/usr/g'], { files: [{ path: '/usr/g', url: '/d/hello.gzc', sha256: hello.sha256, gzip: true }] })
  check('gzip file', /g 18 /.test(r.out), brief(r))
  r = await run(['read', '/usr/blob'], { ahead: true, files: [{ path: '/usr/blob', url: '/d/blob.bin', sha256: sumBlob, size: big.length }] })
  check('ahead true', r.out.startsWith(want), brief(r))
  r = await run(['read', '/usr/blob'], { ahead: ['/usr/blob'], files: [{ path: '/usr/blob', url: '/d/blob.bin', sha256: sumBlob, size: big.length }] })
  check('ahead a list', r.out.startsWith(want), brief(r))
  r = await run(['say', 'x'], { ahead: true, sha256: '7'.repeat(64) })
  check('ahead with a wrong sum refused', r.events?.[0]?.startsWith('error') && r.out === '', brief(r))
  r = await run(['say', 'a'], { ahead: true }, { env: { ORIVON_FILES_LOG: '1' } })
  check('ahead again', ran(r, 'a'), brief(r))
  r = await run(['say', 'x'], { url: ['/d/fresh0', '/d/fresh1'] })
  check('loading tells bytes, growing', r.loaded.length > 0 && r.loaded.every((v, i) => i === 0 || v >= r.loaded[i - 1]) && r.loaded.at(-1) === kid.length, [r.loaded, kid.length, brief(r)])
  r = await run(['say', 'x'], {})
  check('no loading for what the page holds', r.loaded.length === 0, r.loaded)

  // What the page hears of sockets.
  r = await run(['listen', '5601', '600'], {})
  check('listening and unlistening', r.heard.map(([n]) => n).join() === 'refused,listening,unlistening' && r.heard[1][0] === 'listening' && r.heard[0][1].syscall === 'listen' && r.heard[0][1].code === 'EACCES' && r.heard[1][1].port === 5601 && r.heard[1][1].address === '127.0.0.1' && r.heard[1][1].family === 'IPv4' && r.heard[1][1].outside === false && r.heard[2][1].port === 5601, [r.heard, brief(r)])
  r = await run(['connect', '127.0.0.1', '1'], {})
  check('connect refused: errno and the refused event', r.out === 'EACCES\n' && r.heard.length === 1 && r.heard[0][1].syscall === 'connect' && r.heard[0][1].port === 1, [r.heard, brief(r)])
  r = await run(['listen', '80', '10'], {})
  check('listen on 80', r.out !== '', [r.heard, brief(r)])

  // Sockets the page serves.
  const { port1, port2 } = new MessageChannel()
  const seen = []
  port1.onmessage = ({ data }) => {
    seen.push(data.type)
    if (data.type === 'data') { port1.postMessage({ type: 'taken', connection: data.connection, bytes: data.bytes.length }); port1.postMessage({ type: 'data', connection: data.connection, bytes: new TextEncoder().encode(`pong ${new TextDecoder().decode(data.bytes)}`), files: [] }); setTimeout(() => port1.postMessage({ type: 'close', connection: data.connection }), 100) }
  }
  r = await run(['unix', '/run/user/0/sock'], { sockets: [{ path: '/run/user/0/sock', port: port2 }] })
  check('a socket the page serves', r.out === 'got pong ping\nthen 0\n', [seen, brief(r)])
  check('the server hears open, data, close', seen.join() === 'open,data', seen)
  r = await run(['unix', '/run/user/0/sock'], { sockets: [{ path: '/run/user/0/sock', port: port2 }] })
  check('a port used twice is refused, not hung', r.threw !== undefined || r.events?.[0]?.startsWith('error'), brief(r))
  for (const [name, sockets] of [['port not a port', [{ path: '/a', port: 1 }]], ['relative path', [{ path: 'a', port: new MessageChannel().port1 }]], ['17', Array.from({ length: 17 }, (_, i) => ({ path: `/s${i}`, port: new MessageChannel().port1 }))], ['path too long', [{ path: `/${'x'.repeat(110)}`, port: new MessageChannel().port1 }]]]) {
    r = await run(['say'], { sockets })
    check(`refused at the call: sockets ${name}`, r.threw !== undefined, brief(r))
  }

  // An input device the page feeds: a key pressed once it is open.
  const pad = new MessageChannel()
  const heard = []
  pad.port1.onmessage = ({ data }) => { heard.push(data.type); if (data.type === 'open') setTimeout(() => pad.port1.postMessage({ type: 'report', events: new Int32Array([1, 30, 1]) }), 200) }
  r = await run(['evdev', '/dev/input/event0'], { devices: [{ path: '/dev/input/event0', port: pad.port2, describe: { name: 'row pad', bustype: 3, vendor: 1, product: 2, version: 1, keys: [30] } }] })
  check('a device the page feeds: its name, a key and the SYN after it', r.out === 'row pad\n1 30 1\n0 0 0\n', [heard, brief(r)])
  check('the page hears open and close', heard.join() === 'open,close', heard)
  for (const [name, devices] of [['bad path', [{ path: '/dev/x', port: new MessageChannel().port1 }]], ['no port', [{ path: '/dev/input/event0' }]], ['bad joydev', [{ path: '/dev/input/event0', joydev: '/dev/js0', port: new MessageChannel().port1 }]]]) {
    r = await run(['say'], { devices })
    check(`refused at the call: devices ${name}`, r.threw !== undefined, brief(r))
  }

  // Refusals where it cannot be given.
  let threw
  try { cp.spawnSync('/kid.wasm', [], { inPage: { sha256: KID } }) } catch (e) { threw = `${e.api} ${e.message}` }
  check('spawnSync refuses inPage by name', /inPage/.test(threw ?? ''), threw)
  threw = undefined
  try { cp.execFileSync('/kid.wasm', [], { inPage: { sha256: KID } }) } catch (e) { threw = `${e.api} ${e.message}` }
  check('execFileSync refuses inPage', /inPage/.test(threw ?? ''), threw)
  r = await run(['say'], {}, { shell: true })
  check('shell refused by name', (r.error ?? r.threw ?? '').includes('shell'), brief(r))

  // Two at once, the same program; a kill; timeout; AbortSignal.
  const two = await Promise.all([run(['say', '1'], {}), run(['say', '2'], {})])
  check('two at once', ran(two[0], '1') && ran(two[1], '2'), two.map(brief))
  r = await run(['sleep', '20000'], {}, { timeout: 800 })
  check('timeout ends it', r.events?.at(-1) === 'close null', brief(r))
  const ac = new AbortController(); setTimeout(() => ac.abort(), 600)
  r = await run(['sleep', '20000'], {}, { signal: ac.signal })
  check('abort ends it', r.events?.includes('error ABORT_ERR'), brief(r))
}
