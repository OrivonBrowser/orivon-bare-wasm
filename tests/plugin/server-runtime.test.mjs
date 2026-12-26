// What the page starts a server with, over Node's own child_process: the program's address is a script that stands for
// `bare.wasm`, and `fetch` answers from a folder that stands for the site. Windows starts no such script.
import assert from 'node:assert/strict'
import { createHash } from 'node:crypto'
import { chmodSync, existsSync, readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { after, test } from 'node:test'
import { handedAhead, serverFor } from '../../plugin/runtime/server.js'
import { folder, write } from './support.mjs'

const sha = (text) => createHash('sha256').update(text).digest('hex')
/** Says what it was started with, then waits to be told how to end. */
const PROGRAM = `#!${process.execPath}
console.log(JSON.stringify({ args: process.argv.slice(2), cwd: process.cwd(), home: process.env.HOME, mine: process.env.MINE }))
process.stderr.write('err é')
if (process.argv[3] === 'fail') process.exit(4)
setInterval(() => {}, 1000)
`
const real = globalThis.fetch
const asked = []
const running = []
after(() => { globalThis.fetch = real; for (const server of running) server.stop() })

function site (serves = { '/big.bin': 'BIG', '/small.js': 'small' }) {
  const dir = folder({ 'program.cjs': PROGRAM })
  chmodSync(join(dir, 'program.cjs'), 0o755)
  globalThis.fetch = async (url) => { asked.push(url); return url in serves ? new Response(serves[url]) : new Response('no', { status: 404 }) }
  const data = { program: { url: join(dir, 'program.cjs'), sha256: 'a'.repeat(64) }, cwd: dir, later: [join(dir, 'web/big.bin')], workers: { 'bin/relay.js': { url: '/x.bundle', sha256: 'b'.repeat(64) } } }
  const files = [{ path: join(dir, 'web/big.bin'), url: '/big.bin', sha256: sha('BIG') }, { path: join(dir, 'web/small.js'), url: '/small.js', sha256: sha('small') }]
  return { dir, data, files }
}

/** A started server with all it says; `exit` settles when it ends. */
function started (data, options) {
  const server = serverFor(data)({ run: 'bin/relay.js', args: [], env: {}, files: [], ...options })
  const said = { stdout: '', stderr: '' }
  server.onOutput((stream, text) => { said[stream] += text })
  running.push(server)
  return { server, said, exit: new Promise((resolve) => server.onExit((...how) => resolve(how))) }
}

const until = async (condition) => {
  for (const end = Date.now() + 5000; !condition(); await new Promise((resolve) => setTimeout(resolve, 5))) assert.ok(Date.now() < end, 'nothing happened in 5 s')
}
const withProgram = process.platform === 'win32' ? test.skip : test

withProgram('the program runs the server\'s bundle with its arguments and environment, in its folder, and its output is heard', async () => {
  const { dir, data } = site()
  const { server, said, exit } = started(data, { args: ['run', 8174], env: { MINE: 'yes' } })
  await until(() => said.stdout.includes('\n') && said.stderr !== '')
  assert.deepEqual(JSON.parse(said.stdout), { args: [`${dir}/bin/relay.js.bundle`, 'run', '8174'], cwd: dir, home: '/orivon/app', mine: 'yes' })
  assert.equal(said.stderr, 'err é')
  server.stop()
  assert.deepEqual(await exit, [null, 'SIGTERM', undefined])
})

withProgram('a server that ends says its code, and one that hears of it late still does', async () => {
  const { data } = site()
  const { server, exit } = started(data, { args: ['fail'] })
  assert.deepEqual(await exit, [4, null, undefined])
  assert.deepEqual(await new Promise((resolve) => server.onExit((...how) => resolve(how))), [4, null, undefined])
})

test('a start that cannot be made is an exit with no code and the reason in words', async () => {
  const { data } = site()
  for (const [of, run, words] of [[null, 'bin/relay.js', /orivon-sdk build/], [data, 'bin/none.js', /without bin\/none\.js/], [{ ...data, program: { url: '/nowhere', sha256: data.program.sha256 } }, 'bin/relay.js', /ENOENT/]]) {
    const [code, signal, reason] = await started(of, { run }).exit
    assert.deepEqual([code, signal], [null, null])
    assert.match(reason, words)
  }
})

test('the start is handed the bundles and the small files, never a large one', () => {
  const { dir, data, files } = site()
  assert.deepEqual(handedAhead(data, files).map((one) => one.path), [`${dir}/bin/relay.js.bundle`, `${dir}/web/small.js`])
})

withProgram('the large files are written while it runs, once, and are fetched only then', async () => {
  const { dir, data, files } = site()
  asked.length = 0
  const first = started(data, { files })
  const big = join(dir, 'web/big.bin')
  await until(() => existsSync(big) && existsSync(join(dir, '.orivon/bare-files.json')))
  assert.equal(readFileSync(big, 'utf8'), 'BIG')
  assert.ok(!existsSync(`${big}.part`))
  assert.deepEqual(asked, ['/big.bin'])
  first.server.stop()
  await first.exit

  const again = started(data, { files })
  await until(() => again.said.stdout.includes('\n'))
  assert.deepEqual(asked, ['/big.bin'])
  again.server.stop()
  await again.exit
})

withProgram('what an earlier version left is gone before the start, and a file that is not the one built with is not written', async () => {
  const { dir, data, files } = site({ '/big.bin': 'NEW' })
  write(dir, { 'web/big.bin': 'OLD', '.orivon/bare-files.json': JSON.stringify({ [join(dir, 'web/big.bin')]: 'c'.repeat(64) }) })
  const run = started(data, { files })
  await until(() => run.said.stderr.includes('could not be written'))
  assert.ok(!existsSync(join(dir, 'web/big.bin')))
  assert.match(run.said.stderr, /SHA-256/)
  run.server.stop()
  await run.exit
})

withProgram('a stop before the program started starts none', async () => {
  const { data, files } = site()
  const { server, said, exit } = started(data, { files })
  server.stop()
  assert.deepEqual(await exit, [null, 'SIGTERM', undefined])
  assert.equal(said.stdout, '')
})
