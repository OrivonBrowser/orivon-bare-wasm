// Which files of a project are workers: the option, the written starts, the files that use Bare, and what is never one.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import { maskCode } from '../../plugin/code.js'
import * as words from '../../plugin/words.js'
import { findWorkers } from '../../plugin/workers.js'
import { appOf, folder } from './support.mjs'

const WORKER = 'Bare.IPC.write("x")\n'
const find = (files, over) => findWorkers(appOf(folder(files), over))
const levels = (found) => found.findings.map((one) => one.level)

test('code is read without its comments and with its strings apart', () => {
  const { code, strings } = maskCode('// Bare.x\n/* Bare.y */ const a = "Bare.z" + `t ${b}` + /[/"]Bare./.source\n')
  assert.doesNotMatch(code, /Bare/)
  assert.ok(strings.includes('Bare.z'))
  assert.equal(code.split('\n').length, 3)
})

test('a quote in the text of a JSX element opens no string', () => {
  assert.match(maskCode("<p>don't</p>\nBare.exit()\n").code, /Bare\.exit/)
})

test('a file that uses Bare and that nothing loads is a worker; what it loads is not', () => {
  const found = find({ 'main.js': '', 'workers/main.js': "const Bare2 = require('bare-path')\nrequire('./util')\n", 'workers/util.js': WORKER })
  assert.deepEqual([found.named, found.guessed], [[], ['workers/main.js']])
  assert.deepEqual(levels(found), ['hint'])
  assert.match(found.findings[0].what, /^workers: workers\/main\.js \(it uses Bare and the app loads it from nowhere else\)/)
})

test('a start by a written path is named, main process first, and is not asked whether it uses Bare', () => {
  const found = find({
    'main.js': "require('./other')\nconst P = require('pear-runtime')\nP.run(require.resolve('./b.js'))\n",
    'other.js': "const Sidecar = require('bare-sidecar')\nnew Sidecar('./c.js')\n",
    'a.js': "const Sidecar = require('bare-sidecar')\nnew Sidecar(require.resolve('./a-worker'))\n",
    'a-worker.js': '',
    'b.js': '',
    'c.js': ''
  })
  assert.deepEqual(found.named, ['b.js', 'c.js', 'a-worker.js'])
  assert.deepEqual(found.guessed, [])
})

test('a worker that itself loads pear-runtime is found by its use of Bare, whatever it resolves', () => {
  const found = find({
    'main.js': "const P = require('pear-runtime')\nP.run(require.resolve('..' + name))\n",
    'workers/main.js': "const P = require('pear-runtime')\nBare.IPC.write(require.resolve('./thread'))\n",
    'workers/thread.js': WORKER
  })
  assert.deepEqual([found.named, found.guessed], [[], ['workers/main.js']])
})

test('a thread named beside the file that starts it is no worker of the app', () => {
  const found = find({
    'main.js': '',
    'w/main.js': "require('./pool')\nBare.exit()\n",
    'w/pool.js': "const Thread = require('bare-thread')\nconst entry = import.meta.url + 'hash.js'\nnew Thread(entry)\n",
    'w/hash.js': "require('bare-thread')\n"
  })
  assert.deepEqual(found.guessed, ['w/main.js'])
})

test('Electron parts, tests, build scripts, configs, comments, strings and programs of their own are never workers', () => {
  const found = find({
    'main.js': WORKER,
    'preload.js': WORKER,
    'app.js': "const electron = require('electron')\n" + WORKER,
    'test/a.js': WORKER,
    'src/a.test.js': WORKER,
    'scripts/build.mjs': WORKER,
    'x.config.js': WORKER,
    'talk.js': "// Bare.exit()\nconst note = 'Bare.exit()'\nif (globalThis.Bare) window.Bare.exit()\nconst x = typeof Bare\n",
    'types.js': "const Sidecar = require('bare-sidecar')\n",
    'tool/package.json': '{"dependencies":{"bare-thread":"^1"}}',
    'tool/run.js': WORKER,
    'kept/package.json': '{"type":"module"}',
    'kept/run.js': WORKER
  }, { electron: { main: 'main.js', preload: 'preload.js', processes: [] } })
  assert.deepEqual(found.guessed, ['kept/run.js'])
})

test('a workspace is part of the project', () => {
  const found = find({ 'main.js': '', 'package.json': '{"workspaces":["pkg/*"]}', 'pkg/w/package.json': '{"dependencies":{"a":"1"}}', 'pkg/w/run.js': WORKER })
  assert.deepEqual(found.guessed, ['pkg/w/run.js'])
})

test('with no worker, one warning says what to write and where a path is worked out', () => {
  const found = find({ 'main.js': "const P = require('pear-runtime')\n\nP.run(entryFor(name))\n", 'x.js': "db.run('select 1')\n" })
  assert.deepEqual(levels(found), ['warning'])
  assert.equal(found.findings[0].what, words.noWorker(['main.js line 3']))
  assert.match(found.findings[0].what, /"plugins": \{ "orivon-bare-wasm": \{ "entries": \["path\/to\/worker\.js"\] \} \}/)
})

test('"entries" replaces the search, a file below node_modules included', () => {
  const files = { 'main.js': '', 'w.js': WORKER, 'node_modules/lib/worklet.js': '' }
  const found = find(files, { options: { entries: ['./node_modules/lib/worklet.js'] } })
  assert.deepEqual([found.named, found.guessed], [['node_modules/lib/worklet.js'], []])
  assert.match(found.findings[0].what, /as "entries" names them/)
})

test('"entries" refuses no list, an absolute path, one outside the project, a repeat, a missing file and an unknown option', () => {
  const said = (options) => find({ 'main.js': '', 'w.js': '' }, { options }).findings.map((one) => [one.level, one.what])
  for (const entries of [[], 'w.js', ['/w.js'], [1]]) assert.deepEqual(said({ entries }), [['problem', words.entriesShape(entries)]])
  assert.deepEqual(said({ entries: ['../x.js'] }), [['problem', words.entryOutside('../x.js')]])
  assert.deepEqual(said({ entries: ['w.js', './w.js'] }), [['problem', words.entryRepeated('./w.js')]])
  assert.deepEqual(said({ entries: ['none.js'] }), [['problem', words.entryMissing('none.js')]])
  assert.deepEqual(said({ entry: 'w.js' }).at(0), ['problem', words.unknownOption('entry')])
})

/** An Electron main process that starts `./worker.js` by a written path, after `head`. */
const starting = (head = '') => `const { app } = require('electron')\nconst Sidecar = require('bare-sidecar')\n${head}new Sidecar(require.resolve('./worker.js'))\n`

test('a plain-JavaScript bare-* module does not make a file Bare\'s: its starts are read', () => {
  for (const name of ['bare-rpc', 'bare-events']) {
    const found = find({ 'main.js': starting(`const x = require('${name}')\n`), 'worker.js': WORKER })
    assert.deepEqual([found.named, found.guessed], [['worker.js'], []], name)
    assert.deepEqual(levels(found), ['hint'])
    assert.doesNotMatch(found.findings[0].what, /worked out/)
  }
})

test('a file the main process reaches by loads is the page\'s side, whatever it loads', () => {
  const found = find({ 'main.js': "const electron = require('electron')\nrequire('./backend')\n", 'backend.js': "const Sidecar = require('bare-sidecar')\nrequire('bare-fs')\nnew Sidecar(require.resolve('./worker.js'))\n", 'worker.js': WORKER })
  assert.deepEqual([found.named, found.guessed], [['worker.js'], []])
})

test('a build script is no worker, whether by a packer it loads or by the script that runs it', () => {
  const files = {
    'main.js': "require('pear-runtime').run(entryFor('main'))\n",
    'bundle.mjs': "import pack from 'bare-pack'\nimport fs from 'bare-fs'\nawait pack('./workers/main.js')\n",
    'make.js': "require('bare-fs')\nBare.exit()\n",
    'tools/pack.mjs': "import { x } from 'bare-build'\n",
    'workers/main.js': WORKER,
    'package.json': '{"scripts":{"prepare":"node --require ./hook.js make.js && echo ok"}}',
    'hook.js': ''
  }
  const found = find(files)
  assert.deepEqual([found.named, found.guessed], [[], ['workers/main.js']])
})

test('a build script\'s own require.resolve does not hide a worker', () => {
  const found = find({ 'main.js': '', 'bundle.mjs': "import pack from 'bare-pack'\nawait pack(require.resolve('./workers/main.js'))\n", 'workers/main.js': WORKER })
  assert.deepEqual(found.guessed, ['workers/main.js'])
})

test('a file that only reads where it runs is no worker: it uses Bare as no program does', () => {
  const found = find({ 'main.js': '', 'a.js': 'if (Bare.platform) {}\n', 'b.js': "const { arch } = Bare\n", 'c.js': "require('bare-events')\n" })
  assert.deepEqual(found.guessed, [])
})

test('every way of writing a use of Bare is one', () => {
  for (const text of ['const { IPC, argv } = Bare\n', 'globalThis.Bare.IPC.write(1)\n', 'global.Bare.on("exit", f)\n', 'const { argv: args } = globalThis.Bare\n']) {
    assert.deepEqual(find({ 'main.js': '', 'w.js': text }).guessed, ['w.js'], text)
  }
})

test('a regular expression after a condition hides nothing', () => {
  for (const text of ['if (x) /[`]/.test(y)\nBare.IPC.write("x")\n', "while (f(a)) /'/.exec(b)\nBare.exit()\n"]) {
    assert.match(maskCode(text).code, /Bare/, text)
  }
  assert.match(maskCode('const a = (b) / 2; const c = "x" / 1\nBare.exit()\n').code, /\(b\) \/ 2/)
})

test('new URL, import.meta.resolve and require.resolve in the page\'s side are written paths to a worker', () => {
  const main = (line) => `import { app } from 'electron'\nimport Sidecar from 'bare-sidecar'\nimport { createRequire } from 'module'\nconst require = createRequire(import.meta.url)\n${line}\n`
  for (const line of ["new Sidecar(new URL('./b.js', import.meta.url))", "new Sidecar(import.meta.resolve('./b.js'))", "new Sidecar(fileURLToPath(new URL('./b.js', import.meta.url)))"]) {
    const found = find({ 'main.js': main(`new Sidecar(require.resolve('./a.js'))\n${line}`), 'a.js': WORKER, 'b.js': WORKER })
    assert.deepEqual(found.named, ['a.js', 'b.js'], line)
    assert.doesNotMatch(found.findings[0].what, /worked out/)
  }
  const elsewhere = find({ 'main.js': "const electron = require('electron')\nconst P = require('pear-runtime')\nconst paths = require('./paths')\nP.run(paths.main)\nP.run(require.resolve('./w/probe.js'))\n", 'paths.js': "exports.main = require.resolve('./w/main.js')\n", 'w/main.js': WORKER, 'w/probe.js': WORKER })
  assert.deepEqual(elsewhere.named, ['w/probe.js', 'w/main.js'])
})

test('where workers are found and a start by a computed path is seen, the hint says where', () => {
  const found = find({ 'main.js': "const electron = require('electron')\nconst P = require('pear-runtime')\nP.run(require.resolve('./w.js'))\nP.run(entry)\n", 'w.js': WORKER })
  assert.match(found.findings[0].what, /worked out as the app runs, at main\.js line 4: if it is none of these, name it in "entries"$/)
  const none = find({ 'main.js': "const P = require('pear-runtime')\nP.run(require.resolve('./gone.js'))\n" })
  assert.doesNotMatch(none.findings[0].what, /worked out/)
})

const electron = "const { app, utilityProcess } = require('electron')\nconst path = require('path')\n"

test('a file run with the bare command, and one pear-run starts, are started as written', () => {
  for (const line of ["require('child_process').spawn('bare', [require.resolve('./w/main.js'), 'x'])", "const { spawn } = require('node:child_process')\nspawn('bare', ['./w/main.js'])", "const { spawn } = require('child_process')\nspawn('bare', [path.join(__dirname, 'w', 'main.js')], { stdio: 'inherit' })", "const run = require('pear-run')\nrun(require.resolve('./w/main.js'))"]) {
    const found = find({ 'main.js': electron + line, 'w/main.js': WORKER })
    assert.deepEqual([found.named, found.guessed], [['w/main.js'], []], line)
    assert.deepEqual([levels(found), found.runsBare], [['hint'], !line.includes('pear-run')], line)
  }
  const other = find({ 'main.js': electron + "require('child_process').spawn('node', [require.resolve('./w/main.js')])", 'w/main.js': WORKER })
  assert.equal(other.runsBare, false)
})

test('a worker that is handed to what runs Node\'s JavaScript, and that nothing starts, is one line with what starts it', () => {
  const cases = {
    "const { Worker } = require('worker_threads')\nnew Worker(require.resolve('./w/main.js'))": 'a thread of worker_threads',
    "const threads = require('node:worker_threads')\nnew threads.Worker(new URL('./w/main.js', import.meta.url))": 'a thread of worker_threads',
    "const Worker = require('bare-worker')\nnew Worker(require.resolve('./w/main.js'))": 'bare-worker',
    "utilityProcess.fork(path.join(__dirname, 'w/main.js'))": 'utilityProcess.fork()',
    "const cp = require('child_process')\ncp.execFile('bare', [require.resolve('./w/main.js')])": 'child_process.execFile()'
  }
  for (const [line, how] of Object.entries(cases)) {
    const found = find({ 'main.js': electron + line, 'w/main.js': WORKER })
    const warnings = found.findings.filter((one) => one.level === 'warning')
    assert.deepEqual(warnings, [{ level: 'warning', file: 'main.js', what: words.startsNothing('w/main.js', 2 + line.split('\n').length, how) }], line)
    assert.match(warnings[0].what, /^hands w\/main\.js to .* at line \d+, and nothing starts it there: .*PearRuntime\.run\(.*new Sidecar\(/)
  }
})

test('a Node file a page\'s main process gives a thread or a process is none of this', () => {
  const found = find({ 'main.js': electron + "const { Worker } = require('worker_threads')\nnew Worker(require.resolve('./node.js'))\nutilityProcess.fork(path.join(__dirname, 'node.js'))\nrequire('pear-runtime').run(require.resolve('./w/main.js'))\n", 'node.js': "require('fs')\n", 'w/main.js': WORKER })
  assert.deepEqual(levels(found), ['hint'])
})
