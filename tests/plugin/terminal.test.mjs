// A project that is a program of the terminal: `terminal.run` is the worker, the page gets the module that starts it, and that
// module gives it a terminal: what is typed, a new size, output that waits, and a signal. The program is a script that stands for
// `bare.wasm` over Node's own child_process, which knows no terminal, so what `spawn` is handed is read from a stand-in of it.
import assert from 'node:assert/strict'
import { chmodSync, readFileSync } from 'node:fs'
import { join } from 'node:path'
import { after, test } from 'node:test'
import plugin, { LATER_ABOVE } from '../../plugin/index.js'
import { serverFor } from '../../plugin/runtime/server.js'
import * as words from '../../plugin/words.js'
import { program } from './programs.mjs'
import { appOf, folder } from './support.mjs'

const terminal = (over = {}) => ({ run: 'bin.mjs', with: 'bare', kind: 'command', args: [], env: {}, files: [], ...over })
const FILES = {
  'package.json': '{"name":"app"}',
  'bin.mjs': "import './app.js'\n",
  'app.js': "new Bare.Thread(require.resolve('./workers/main.js'))\n",
  'workers/main.js': "Bare.IPC.write('a program of its own')\n"
}
const siteApp = (dir, over = {}) => appOf(dir, { appPath: '/orivon/app', electron: undefined, terminal: terminal(), env: program(), ...over })

test('terminal.run is the one worker, and the page gets the module that starts it, under `terminals`', async () => {
  const app = siteApp(folder(FILES))
  const setup = await plugin.setup(app)
  assert.deepEqual(setup.sources, ['bin.mjs'])
  assert.equal(setup.imports, undefined)
  assert.equal(setup.servers, undefined)
  assert.deepEqual(Object.keys(setup.terminals), ['bare'])
  assert.match(readFileSync(setup.terminals.bare, 'utf8'), /serverFor\(null\)/)
  assert.deepEqual(setup.manifest, { crossOriginIsolated: true, capabilities: { fs: {}, net: { concurrentSockets: 512 } } })
  assert.ok(setup.findings.some((one) => one.what === words.programFound('terminal', 'bin.mjs', [])))
})

test('a terminal.run that is no file, and a program something else runs', async () => {
  const setup = await plugin.setup(siteApp(folder(FILES), { terminal: terminal({ run: 'none.mjs' }) }))
  assert.deepEqual(setup.findings.map((one) => one.what), [words.programMissing('terminal', 'none.mjs')])
  assert.deepEqual(await plugin.setup(siteApp(folder(FILES), { terminal: terminal({ with: 'node' }) })), {})
})

test('the build bundles the program with what it starts, and says what it made and which files come later', async () => {
  const app = siteApp(folder({ ...FILES, 'words.bin': 'x'.repeat(LATER_ABOVE + 1) }), { terminal: terminal({ files: ['words.bin'] }) })
  const setup = await plugin.setup(app)
  const built = await setup.build()
  assert.deepEqual(Object.keys(built.files).sort(), ['THIRD-PARTY-NOTICES', 'bare.wasm', 'bin.mjs.bundle'])
  assert.match(built.files['bin.mjs.bundle'].toString(), /a program of its own/)
  assert.ok(built.findings.some((one) => /a WebAssembly program, bare\.wasm and 1 bundle/.test(one.what)))
  assert.ok(built.findings.some((one) => /"terminal\.files".*after the program has started/.test(one.what)))
})

/** Says each line it is sent, and ends at `end`. */
const PROGRAM = `#!${process.execPath}
process.stdout.write('ready ' + JSON.stringify(process.argv.slice(3)) + '\\n')
process.on('SIGINT', () => process.exit(130))
process.stdin.on('data', (text) => { if (String(text).includes('end')) process.exit(3); process.stdout.write('got ' + text) })
`
const running = []
after(() => { for (const one of running) one.stop() })

function started (args = []) {
  const dir = folder({ 'program.cjs': PROGRAM })
  chmodSync(join(dir, 'program.cjs'), 0o755)
  const data = { program: { url: join(dir, 'program.cjs'), sha256: 'a'.repeat(64) }, cwd: dir, workers: { 'bin.mjs': { url: '/x.bundle', sha256: 'b'.repeat(64) } } }
  const child = serverFor(data)({ run: 'bin.mjs', args, terminal: { columns: 80, rows: 24 } })
  running.push(child)
  const said = { text: '' }
  child.onOutput((stream, text) => { said.text += text })
  return { child, said, exit: new Promise((resolve) => child.onExit((...how) => resolve(how))) }
}
const until = async (condition) => {
  for (const end = Date.now() + 5000; !condition(); await new Promise((resolve) => setTimeout(resolve, 5))) assert.ok(Date.now() < end, 'nothing happened in 5 s')
}
const withProgram = process.platform === 'win32' ? test.skip : test

withProgram('what is typed reaches it, before it has started too', async () => {
  const { child, said, exit } = started(['--message', 'two words'])
  child.write('early\n')
  await until(() => said.text.includes('got early'))
  assert.match(said.text, /^ready \["--message","two words"\]\n/)
  child.write('end\n')
  assert.deepEqual(await exit, [3, null, undefined])
})

withProgram('its output waits while it is held, and it takes the signal it is stopped with', async () => {
  const { child, said, exit } = started()
  await until(() => said.text.includes('ready'))
  child.pause()
  child.write('held\n')
  await new Promise((resolve) => setTimeout(resolve, 100))
  assert.ok(!said.text.includes('held'))
  child.resume()
  await until(() => said.text.includes('got held'))
  child.resize(100, 30)
  child.stop('SIGINT')
  assert.deepEqual(await exit, [130, null, undefined])
})

test('a server is given no terminal to type in', () => {
  const server = serverFor(null)({ run: 'bin.mjs' })
  assert.equal(server.write, undefined)
  assert.equal(server.resize, undefined)
})
