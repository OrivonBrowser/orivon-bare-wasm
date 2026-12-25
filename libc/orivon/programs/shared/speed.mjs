// speed.mjs <folder of the built programs> node|chromium [rounds]: each program unshared, shared with every check, and
// shared with the checks arena/own.ts leaves out. The best of the rounds. SHIM names the host's checkout; Chromium needs
// Playwright (PLAYWRIGHT names a package.json it is found from).
import { readFileSync } from 'node:fs'
import { createRequire } from 'node:module'

const [folder, where, rounds = '3'] = process.argv.slice(2)
const SHIM = process.env.SHIM
const here = new URL('.', import.meta.url).pathname
const esbuild = createRequire(`${SHIM}/package.json`)('esbuild')
const built = await esbuild.build({
  stdin: { contents: `export { addArena } from './src/shim/wasix/arena/rewrite'\nexport { followMemoryGrowth } from './src/shim/wasix/memory-bounds'`, resolveDir: SHIM, loader: 'ts' },
  bundle: true, format: 'iife', globalName: 'lib', write: false, logLevel: 'error'
})
const script = built.outputFiles[0].text + readFileSync(here + 'speed-run.js', 'utf8')
const programs = [['zstd', ['zstd']], ['sqlite', ['speedtest1', '--size', '25', ':memory:']]]
let run, close = async () => {}
if (where === 'node') {
  const one = new Function(script + '\nreturn (bytes, variant, args) => runOne(bytes, variant, args, lib)')()
  run = async (name, variant, args) => await one(readFileSync(`${folder}/${name}.wasm`), variant, args)
} else {
  const { chromium } = createRequire(process.env.PLAYWRIGHT ?? `${SHIM}/package.json`)('playwright')
  // The full browser in its new headless mode: the headless shell is another build and crashes a tab on a trap.
  const browser = await chromium.launch({ channel: 'chromium' })
  run = async (name, variant, args) => {
    const page = await browser.newPage()
    await page.route('https://speed.invalid/**', (route) => {
      const path = new URL(route.request().url()).pathname
      const headers = { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' }
      if (path === '/') return route.fulfill({ headers, contentType: 'text/html', body: '' })
      if (path === '/lib.js') return route.fulfill({ headers, contentType: 'text/javascript', body: script })
      return route.fulfill({ headers, contentType: 'application/wasm', body: readFileSync(folder + path) })
    })
    await page.goto('https://speed.invalid/')
    const result = await page.evaluate(async ({ name, variant, args }) => {
      const code = `importScripts('https://speed.invalid/lib.js'); onmessage = async () => postMessage(await runOne(new Uint8Array(await (await fetch('https://speed.invalid/${name}.wasm')).arrayBuffer()), '${variant}', ${JSON.stringify(args)}, lib))`
      const worker = new Worker(URL.createObjectURL(new Blob([code], { type: 'text/javascript' })))
      return await new Promise((resolve, reject) => { worker.onmessage = (event) => resolve(event.data); worker.onerror = (event) => reject(new Error(event.message)); worker.postMessage(0) })
    }, { name, variant, args })
    await page.close()
    return result
  }
  close = async () => await browser.close()
}
for (const [name, args] of programs) {
  let unshared
  for (const variant of ['unshared', 'checked', 'elided']) {
    const all = []
    for (let i = 0; i < Number(rounds); i++) all.push(await run(name, variant, args))
    const best = all.reduce((a, b) => b.ms < a.ms ? b : a)
    unshared ??= best.ms
    console.log(where, name, variant, Math.round(best.ms), 'ms', (best.ms / unshared).toFixed(2), 'all', all.map((r) => Math.round(r.ms)).join(' '), 'bytes', best.size, /TOTAL/.test(best.out) ? '' : JSON.stringify(best.out.slice(-80)))
  }
}
await close()
