// The runtime over Node's own child_process: it is plain Node code. The program's address is a script that stands for
// `bare.wasm` and speaks on descriptor 3 as a worker does.
// Windows starts no such script, and the runtime never runs there but in a page: those tests are left out on it.
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { chmodSync, cpSync, readFileSync, symlinkSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { test } from 'node:test'
import { setTimeout as sleep } from 'node:timers/promises'
import { pathToFileURL } from 'node:url'
import { Corestore, Hyperswarm } from '../../plugin/runtime/in-worker.js'
import { pearRunFor } from '../../plugin/runtime/pear-run.js'
import { pearRuntimeFor } from '../../plugin/runtime/pear-runtime.js'
import { sidecarFor } from '../../plugin/runtime/sidecar.js'
import { spawnFor } from '../../plugin/runtime/child-process.js'
import { startOf } from '../../plugin/runtime/start.js'
import { writeScratch } from '../../plugin/scratch.js'
import { folder, write } from './support.mjs'

/** Says what it was started with, then echoes descriptor 3 until it ends. `exit <code>` and `close` on the pipe do that. */
const PROGRAM = `#!${process.execPath}
const net = require('node:net')
const ipc = new net.Socket({ fd: 3, readable: true, writable: true })
const args = process.argv.slice(2)
console.log(JSON.stringify({ args, cwd: process.cwd(), home: process.env.HOME, path: process.env.PATH === undefined }))
console.error('err line')
process.stdin.on('data', (data) => process.stdout.write('in:' + data))
ipc.on('error', () => {})
ipc.on('data', (data) => {
  const text = String(data)
  if (text.startsWith('exit ')) process.exit(Number(text.slice(5)))
  if (text === 'close') { ipc.end(); setTimeout(() => process.exit(0), 200); return }
  ipc.write(text)
})
ipc.on('end', () => process.exit(0))
`

function site () {
  const dir = folder({ 'program.cjs': PROGRAM })
  chmodSync(join(dir, 'program.cjs'), 0o755)
  const data = { program: { url: join(dir, 'program.cjs'), sha256: 'a'.repeat(64) }, cwd: dir, bare: '1.40.2', workers: { 'workers/main.js': { url: '/x/workers/main.js.bundle', sha256: 'b'.repeat(64) } } }
  return { dir, data, Sidecar: sidecarFor(data) }
}

const text = async (stream) => {
  let said = ''
  for await (const chunk of stream) said += chunk
  return said
}

/** A started sidecar whose streams are piped, with everything it says gathered. */
function started (Sidecar, ...rest) {
  const sidecar = new Sidecar('workers/main.js', ...(rest.length === 0 ? [[], { stdio: 'pipe' }] : rest))
  const events = []
  let said = ''
  sidecar.on('data', (chunk) => { said += chunk })
  sidecar.on('exit', (code, signal) => events.push(['exit', code, signal]))
  sidecar.on('error', (error) => events.push(['error', error]))
  const closed = new Promise((resolve) => sidecar.once('close', () => { events.push(['close']); resolve() }))
  return { sidecar, events, closed, heard: () => said }
}

const withProgram = process.platform === 'win32' ? test.skip : test
const until = async (condition) => { while (!condition()) await sleep(5) }

withProgram('the child is the program with the worker\'s bundle, the app\'s arguments, and the same values as the early start', async () => {
  const { dir, data, Sidecar } = site()
  const { sidecar, closed } = started(Sidecar, ['--no-updates', '3'], { stdio: 'pipe' })
  assert.equal(typeof sidecar._process.on, 'function')
  assert.equal(sidecar._ipc, sidecar._process.stdio[3])
  const early = startOf(data, 'workers/main.js')
  assert.deepEqual(sidecar._process.spawnargs, ['bare', ...early.args, '--no-updates', '3'])
  const out = text(sidecar.stdout)
  const err = text(sidecar.stderr)
  sidecar.end()
  await closed
  assert.deepEqual(JSON.parse((await out).split('\n')[0]), { args: [`${dir}/workers/main.js.bundle`, '--no-updates', '3'], cwd: dir, home: '/orivon/app', path: true })
  assert.equal(await err, 'err line\n')
  assert.deepEqual(Sidecar.versions, { bare: '1.40.2' })
})

withProgram('the IPC connection goes both ways, and an app may read descriptor 3 and exit from _process', async () => {
  const { Sidecar } = site()
  const { sidecar, heard, closed, events } = started(Sidecar)
  let raw = ''
  let code
  sidecar._process.stdio[3].on('data', (chunk) => { raw += chunk })
  sidecar._process.on('exit', (value) => { code = value })
  sidecar.write('hello')
  await until(() => heard() === 'hello' && raw === 'hello')
  sidecar.write('exit 3')
  await closed
  assert.equal(code, 3)
  assert.deepEqual(events.map((one) => one.slice(0, 2)), [['exit', 3], ['close']])
})

withProgram('a path, a file: URL, a URL object and a relative path name the same worker', async () => {
  const { dir, Sidecar } = site()
  for (const entry of [`${dir}/workers/main.js`, pathToFileURL(`${dir}/workers/main.js`).href, pathToFileURL(`${dir}/workers/main.js`), './workers/main.js']) {
    const sidecar = new Sidecar(entry, { stdio: 'pipe' })
    assert.equal(sidecar._process.spawnargs[1], `${dir}/workers/main.js.bundle`)
    sidecar.on('data', () => {})
    sidecar.stdout.resume()
    sidecar.stderr.resume()
    sidecar.end()
    await once(sidecar, 'close')
  }
})

withProgram('stdin reaches the worker, and ignore and inherit leave no stream', async () => {
  const { Sidecar } = site()
  const { sidecar, closed } = started(Sidecar)
  let out = ''
  sidecar.stdout.on('data', (chunk) => { out += chunk })
  sidecar.stderr.resume()
  sidecar.stdin.write('typed')
  await until(() => out.includes('in:typed'))
  sidecar.destroy()
  await closed

  const quiet = new Sidecar('workers/main.js', [], { stdio: ['ignore', 'ignore', 'ignore'] })
  assert.deepEqual([quiet.stdin, quiet.stdout, quiet.stderr], [null, null, null])
  quiet.on('data', () => {})
  quiet.end()
  await once(quiet, 'close')
})

withProgram('kill before the worker runs and after it, and destroy, end it with the signal', async () => {
  const { Sidecar } = site()
  for (const signal of ['SIGKILL', undefined]) {
    const early = started(Sidecar)
    assert.equal(early.sidecar.kill(signal), true)
    early.sidecar.stdout.resume()
    early.sidecar.stderr.resume()
    await early.closed
    assert.deepEqual(early.events[0], ['exit', null, signal ?? 'SIGTERM'])
  }
  const late = started(Sidecar)
  late.sidecar.stdout.resume()
  late.sidecar.stderr.resume()
  late.sidecar.write('ready')
  await until(() => late.heard() === 'ready')
  late.sidecar.destroy()
  await late.closed
  assert.deepEqual(late.events.map((one) => one[0]), ['exit', 'close'])
  assert.equal(late.events[0][2], 'SIGTERM')
})

withProgram('a write after the worker left is dropped, with no error', async () => {
  const { Sidecar } = site()
  const { sidecar, events, closed } = started(Sidecar)
  const ended = once(sidecar, 'end')
  sidecar.write('close')
  await ended
  await new Promise((resolve) => sidecar.write('late', (error) => resolve(assert.ok(!error))))
  sidecar.end('later')
  await closed
  assert.ok(!events.some((one) => one[0] === 'error'))
})

withProgram('a start that cannot be made is the instance, then error, then close, with Node\'s fields', async () => {
  const { dir, data } = site()
  const cases = [
    [sidecarFor(null), 'workers/main.js', 'unavailable', /orivon-sdk build/],
    [sidecarFor({ cwd: dir, workers: {} }), 'workers/main.js', 'unavailable', /built with no Bare worker.*"entries"/],
    [sidecarFor(data), 'workers/none.js', 'invalid', /workers\/none\.js is not one of the workers/],
    [sidecarFor(data), '/etc/passwd', 'invalid', /no file of the app's source tree/],
    [sidecarFor(data), dir, 'invalid', /no file of the app's source tree/]
  ]
  for (const [Sidecar, entry, orivonCode, words] of cases) {
    const sidecar = new Sidecar(entry, ['a'], { stdio: 'pipe' })
    assert.equal(typeof sidecar._process.on, 'function')
    assert.equal(sidecar._ipc, sidecar._process.stdio[3])
    const events = []
    let failure
    const wrote = new Promise((resolve) => sidecar.write('x', resolve))
    sidecar.on('error', (error) => { events.push('error'); failure = error })
    sidecar.on('close', () => events.push('close'))
    await once(sidecar, 'close').catch(() => {})
    await sleep(5)
    assert.deepEqual(events, ['error', 'close'], entry)
    assert.ok(await wrote)
    assert.deepEqual([failure.code, failure.errno, failure.orivonCode], ['ENOENT', -2, orivonCode])
    assert.match(failure.message, words)
    assert.equal(sidecar.kill(), false)
  }
})

withProgram('a program the host cannot start is the child\'s own error, then close', async () => {
  const { data } = site()
  const Sidecar = sidecarFor({ ...data, program: { url: '/nowhere/bare.wasm', sha256: data.program.sha256 } })
  const sidecar = new Sidecar('workers/main.js', [], { stdio: 'pipe' })
  const events = []
  sidecar.on('error', (error) => events.push(error.code))
  await new Promise((resolve) => sidecar.on('close', resolve))
  assert.deepEqual(events, ['ENOENT'])
})

test('PearRuntime.run is a Sidecar with piped streams; new PearRuntime, Corestore and Hyperswarm throw by name', async () => {
  const { Sidecar } = site()
  const PearRuntime = pearRuntimeFor(Sidecar)
  for (const start of [PearRuntime.run, PearRuntime.prototype.run]) {
    const sidecar = start.call({}, 'workers/main.js')
    assert.ok(sidecar instanceof Sidecar)
    assert.notEqual(sidecar.stdout, null)
    sidecar.destroy()
    await once(sidecar, 'close')
  }
  const ignored = PearRuntime.run('workers/main.js', [], { stdio: 'ignore' })
  assert.equal(ignored.stdout, null)
  ignored.destroy()
  await once(ignored, 'close')
  assert.throws(() => new PearRuntime(), /Orivon updates apps itself/)
  assert.throws(() => new Corestore('/data'), /rocksdb-native/)
  assert.throws(() => new Hyperswarm(), /udx-native/)
})

test('the modules written into the scratch folder import the package by its name', async () => {
  const dir = folder()
  const packaged = join(dir, 'node_modules/orivon-bare-wasm')
  write(packaged, { 'package.json': readFileSync(new URL('../../packaging/package.template.json', import.meta.url), 'utf8') })
  cpSync(new URL('../../plugin/', import.meta.url), join(packaged, 'plugin'), { recursive: true })
  const { sidecar, pearRuntime } = writeScratch(join(dir, '.orivon/plugins/orivon-bare-wasm'), site().data)
  const Sidecar = (await import(pathToFileURL(sidecar))).default
  const PearRuntime = (await import(pathToFileURL(pearRuntime))).default
  assert.deepEqual(Sidecar.versions, { bare: '1.40.2' })
  assert.equal(typeof PearRuntime.run, 'function')
})

test('the runtime loads Node\'s modules and its own, and nothing else', () => {
  for (const name of ['sidecar.js', 'pear-runtime.js', 'in-worker.js', 'corestore.js', 'hyperswarm.js', 'start.js']) {
    const source = readFileSync(new URL(`../../plugin/runtime/${name}`, import.meta.url), 'utf8')
    for (const [, specifier] of source.matchAll(/^(?:import|export)\b.*?\bfrom '([^']+)'/gm)) {
      assert.match(specifier, /^(child_process|events|path|stream|url|\.\/[a-z-]+\.js)$/, `${name}: ${specifier}`)
    }
  }
})

withProgram('pear-run starts a file as a sidecar and gives its pipe, a crash its own event', async () => {
  const { dir, Sidecar } = site()
  const run = pearRunFor(Sidecar)
  for (const link of [join(dir, 'workers/main.js'), pathToFileURL(join(dir, 'workers/main.js')).href]) {
    const pipe = run(link, ['x'])
    assert.ok(pipe._process.spawnargs.includes('x'))
    pipe.write('hello')
    assert.equal(String((await once(pipe, 'data'))[0]), 'hello')
    const crashed = once(pipe, 'crash')
    pipe.write('exit 3')
    assert.deepEqual((await crashed)[0], { exitCode: 3 })
  }
  assert.throws(() => run('pear://abc'), { code: 'ERR_ORIVON_NOT_APPLICABLE', message: /pear:\/\/abc.* a page starts only the workers its site was built with/ })
})

withProgram('spawn of the bare command runs the site\'s program with the worker\'s bundle, and every other command is the spawn behind it', async () => {
  const { dir, data } = site()
  const wrapped = spawnFor(data, spawn)
  const child = wrapped('bare', [join(dir, 'workers/main.js'), '--flag'], { stdio: ['pipe', 'pipe', 'pipe', 'pipe'] })
  const out = text(child.stdout)
  child.stdio[3].end()
  await once(child, 'close')
  assert.deepEqual(JSON.parse((await out).split('\n')[0]).args, [`${dir}/workers/main.js.bundle`, '--flag'])
  const other = wrapped(process.execPath, ['-e', 'process.exit(7)'])
  assert.deepEqual(await once(other, 'exit'), [7, null])
  const none = wrapped('bare', ['elsewhere.js'], {})
  assert.equal((await once(none, 'error'))[0].code, 'ENOENT')
  const asked = wrapped('bare', ['--version'])
  assert.equal((await once(asked, 'error'))[0].path, 'bare')
})
