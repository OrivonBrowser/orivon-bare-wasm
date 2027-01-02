// run.mjs [dist]: the built toy in a real Chromium that is no Orivon. `window.orivon.fs` is answered by this script over HTTP from one store in
// memory, which two tabs share and which keeps what a closed page had written. Needs SHIM (for the store and esbuild) and playwright.
import { createServer } from 'node:http'
import { readFileSync, existsSync, statSync } from 'node:fs'
import { createRequire } from 'node:module'
import { join } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'
import { mkdtempSync } from 'node:fs'
import { tmpdir } from 'node:os'

const shim = process.env.SHIM
if (!shim) throw new Error('SHIM names a checkout of orivon-shim')
const here = fileURLToPath(new URL('./', import.meta.url))
const dist = process.argv[2] ?? join(here, 'dist')
const esbuild = createRequire(join(shim, 'package.json'))('esbuild')
const { chromium } = createRequire(import.meta.url)(process.env.PLAYWRIGHT ?? 'playwright')
const wire = createRequire(import.meta.url)(process.env.WIRE ?? join(here, '../../plugin/runtime/page/storage/wire.cjs'))

const out = join(mkdtempSync(join(tmpdir(), 'toy-')), 'fs.mjs')
await esbuild.build({ entryPoints: [join(shim, 'scripts/wasix-tab/memory-fs.ts')], bundle: true, platform: 'node', format: 'esm', outfile: out, logLevel: 'error', absWorkingDir: shim, alias: { 'path/posix': join(shim, 'src/shim/polyfills/path.ts') } })
const { memoryFs } = await import(pathToFileURL(out).href)

const handles = new Map()
let lastHandle = 0
const bytes = (value) => (value instanceof ArrayBuffer ? new Uint8Array(value) : value && value.constructor === Object ? Object.fromEntries(Object.entries(value).map(([k, v]) => [k, bytes(v)])) : value)
async function call ([handle, method, args]) {
  const target = handle === 0 ? memoryFs : handles.get(handle)
  const result = await target[method](...args.map(bytes))
  if (method === 'open') {
    handles.set(++lastHandle, result)
    return { handle: lastHandle, id: result.id }
  }
  if (method === 'close') handles.delete(handle)
  return result
}

// The Node globals Orivon's preload gives a page.
const globals = await esbuild.build({ stdin: { contents: "import { Buffer } from 'buffer/'; window.Buffer = Buffer; import { installGlobals, NODE_IDENTITY, VIRTUAL_ROOT, VIRTUAL_TMPDIR } from './src/shim/globals.ts'; installGlobals({ root: VIRTUAL_ROOT, tmpdir: VIRTUAL_TMPDIR, node: NODE_IDENTITY }, window)", resolveDir: shim, loader: 'ts' }, bundle: true, format: 'iife', write: false, logLevel: 'error', absWorkingDir: shim })

const page = `
const wire = (() => { const module = { exports: {} }; ${readFileSync(process.env.WIRE ?? join(here, '../../plugin/runtime/page/storage/wire.cjs'), 'utf8')}; return module.exports })()
const views = (value) => value instanceof ArrayBuffer ? new Uint8Array(value) : Array.isArray(value) ? value.map(views) : value && value.constructor === Object ? Object.fromEntries(Object.entries(value).map(([k, v]) => [k, views(v)])) : value
const rpc = async (handle, method, args) => {
  const response = await fetch('/__rpc', { method: 'POST', body: wire.encode([handle, method, args]).slice() })
  let answer
  wire.decoderOf((one) => { answer = one })(new Uint8Array(await response.arrayBuffer()))
  const [failed, value] = answer
  if (failed) throw Object.assign(new Error(value.message), value.fields)
  return views(value)
}
const handleOf = ({ handle, id }) => ({
  id,
  closed: new Promise(() => {}),
  ...Object.fromEntries(['close', 'read', 'write', 'stat', 'truncate', 'sync'].map((name) => [name, (...args) => rpc(handle, name, args)]))
})
const fs = Object.fromEntries(['readFile', 'writeFile', 'mkdir', 'readdir', 'stat', 'rm', 'rename'].map((name) => [name, (...args) => rpc(0, name, args)]))
fs.open = async (...args) => handleOf(await rpc(0, 'open', args))
globalThis.orivon = { version: 0, fs };
` + globals.outputFiles[0].text

const types = { html: 'text/html', js: 'text/javascript', wasm: 'application/wasm', json: 'application/json' }
const headers = {
  'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp',
  'Content-Security-Policy': "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self' blob:; connect-src 'self'"
}
const server = createServer((request, response) => {
  const path = decodeURIComponent(new URL(request.url, 'http://x').pathname)
  if (path === '/__rpc') {
    const parts = []
    request.on('data', (part) => parts.push(part))
    request.on('end', async () => {
      let message
      wire.decoderOf((one) => { message = one })(new Uint8Array(Buffer.concat(parts)))
      let answer
      try {
        answer = [false, await call(message)]
      } catch (error) {
        answer = [true, { message: error.message, fields: { name: error.name, code: error.code, platformCode: error.platformCode } }]
      }
      response.writeHead(200, headers)
      response.end(wire.encode(answer))
    })
    return
  }
  if (path === '/__orivon.js') { response.writeHead(200, { ...headers, 'Content-Type': 'text/javascript' }); response.end(page); return }
  let file = join(dist, path === '/' ? 'index.html' : path)
  if (!existsSync(file) || statSync(file).isDirectory()) { response.writeHead(404, headers); response.end(); return }
  let body = readFileSync(file)
  // The toy asks for no visitor page's help: `orivon` comes before the site's own scripts.
  if (file.endsWith('index.html')) body = Buffer.from(body.toString().replace(/<script src="\/orivon-gate[^<]*<\/script>/g, '').replace('<head>', '<head><script src="/__orivon.js"></script>'))
  response.writeHead(200, { ...headers, 'Content-Type': types[file.split('.').pop()] ?? 'application/octet-stream' })
  response.end(body)
})
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve))
const origin = `http://127.0.0.1:${server.address().port}`
const browser = await chromium.launch({ channel: 'chromium', ...(process.env.CHROMIUM === undefined ? {} : { executablePath: process.env.CHROMIUM }) })
const context = await browser.newContext()

const open = async (query) => {
  const tab = await context.newPage()
  tab.on('pageerror', (error) => console.log(`  page error: ${error.message}`))
  tab.on('console', (message) => { if (process.env.LOG || /orivon|Error|error/.test(message.text())) console.log(`  console: ${message.text().slice(0, 600)}`) })
  await tab.goto(`${origin}/?${query}`)
  return tab
}
const finish = async (tab) => {
  await tab.waitForFunction(() => window.toy?.done === true, undefined, { timeout: Number(process.env.WAIT ?? 60_000) }).catch(() => console.log('  TIMED OUT'))
  return await tab.evaluate(() => window.toy.lines)
}
const run = async (name, query, keepOpen = false) => {
  console.log(`== ${name} (?${query})`)
  const tab = await open(query)
  for (const line of await finish(tab)) console.log(`  ${line}`)
  if (!keepOpen) await tab.close()
  return tab
}

const steps = process.env.STEPS?.split(',') ?? ['write', 'read', 'closed', 'two', 'worker', 'bench']
if (steps.includes('write')) await run('a page writes', 'do=write')
if (steps.includes('read')) await run('a second page reads it', 'do=read')
if (steps.includes('closed')) {
  await run('a page writes and is closed with everything open', 'do=write&keep&dir=cut')
  await run('what it had written is there', 'do=read&dir=cut')
}
if (steps.includes('two')) {
  const first = await run('one tab holds a folder', 'do=write&keep&dir=held', true)
  await run('a second tab on the same folder', 'do=second&dir=held')
  await first.close()
  await run('after the first is closed', 'do=second&dir=held')
}
if (steps.includes('worker')) await run('a worker and the page on one folder', 'do=worker&dir=shared')
if (steps.includes('bench')) {
  await run('the numbers in the page', 'do=bench&dir=bench')
  await run('the same in a worker', 'do=workerbench&dir=bench-worker')
}
await browser.close()
server.close()
