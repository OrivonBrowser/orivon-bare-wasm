// One site that starts programs, built by vite 7, vite 8, webpack 5 and esbuild with what orivon-shim documents for each.
// node bundlers-build.mjs <Orivon folder> <out folder>; the other bundlers are read from SPAWN_IN_PAGE_BUNDLERS/<v7|v8|wp>/node_modules.
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { createRequire } from 'node:module'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'
const [orivon, out] = process.argv.slice(2)
const at = process.env.SPAWN_IN_PAGE_BUNDLERS ?? '/tmp/spawn-in-page'
const own = createRequire(join(orivon, 'package.json'))
const src = join(orivon, 'tmp-rowspawn-site')
rmSync(src, { recursive: true, force: true }); mkdirSync(src, { recursive: true })
writeFileSync(join(src, 'main.js'), `
import { spawn, execFile, exec, execFileSync } from 'child_process'
import * as fs from 'node:fs'
const one = (name, make) => new Promise((resolve) => {
  const t = setTimeout(() => resolve(name + ' HANG'), 30000)
  const done = (v) => { clearTimeout(t); resolve(name + ' ' + v) }
  try {
    const c = make(done)
    if (c?.stdout) { let s = ''; c.stdout.on('data', (d) => { s += d }); c.on('error', (e) => done('error ' + e.code)); c.on('close', (n) => done(JSON.stringify(s) + ' ' + n)); c.stdin?.end() }
  } catch (e) { done('threw ' + (e.code ?? e.message).slice(0, 120)) }
})
globalThis.go = async () => {
  const out = []
  out.push(await one('spawn', () => spawn('/kid.wasm', ['say', 'a'])))
  out.push(await one('execFile', (done) => execFile('/kid.wasm', ['say', 'b'], (e, o) => done(JSON.stringify(o) + ' ' + (e?.code ?? 0)))))
  out.push(await one('exec', (done) => exec('echo c | tr a-z A-Z', (e, o) => done(JSON.stringify(o) + ' ' + (e?.code ?? 0)))))
  out.push(await one('exec program from the shell', (done) => exec('printf x | /kid.wasm cat', (e, o) => done(JSON.stringify(o) + ' ' + (e?.code ?? 0)))))
  out.push(await one('node -e', () => spawn('node', ['-e', 'console.log("d")'])))
  out.push(await one('system', () => spawn('/kid.wasm', ['cat'], {})))
  await fs.promises.writeFile('/orivon/app/f.js', 'process.on("message", (m) => { process.send(m + 1); process.disconnect() })')
  out.push(await one('fork', (done) => { const { fork } = require_(); const c = fork('/orivon/app/f.js'); c.on('message', (m) => done('got ' + m)); c.on('error', (e) => done('error ' + e.code)); c.send(1); return undefined }))
  await new Promise((r) => setTimeout(r, 1500))
  out.push(await one('execFileSync', (done) => done(JSON.stringify(String(execFileSync('/kid.wasm', ['say', 's']))))))
  return out
}
import * as all from 'child_process'
const require_ = () => all
`)
writeFileSync(join(src, 'index.html'), '<!doctype html><html><head><title>spawn bundle</title><script type="module" src="./main.js"></script></head><body></body></html>')
const aliases = JSON.parse(readFileSync(own.resolve('orivon-shim/aliases'), 'utf8')).modules
const assets = async (dir) => { const { shimAssets } = await import(pathToFileURL(own.resolve('orivon-shim')).href); for (const { name, path } of shimAssets()) cpSync(path, join(dir, name)) }
const only = (process.env.SPAWN_IN_PAGE_ONLY ?? 'v7 v8 wp es').split(' ')
for (const version of ['v7', 'v8']) {
  if (!only.includes(version)) continue
  const dir = join(out, version)
  try {
    const vite = await import(pathToFileURL(join(at, version, 'node_modules/vite/dist/node/index.js')).href)
    const { orivonShim } = await import(pathToFileURL(own.resolve('orivon-shim/vite')).href)
    await vite.build({ configFile: false, root: src, base: './', logLevel: 'error', plugins: [orivonShim()], resolve: { alias: Object.entries(aliases).map(([name, to]) => ({ find: new RegExp(`^${name.replace(/[/]/g, '\\/')}$`), replacement: to })) }, build: { outDir: dir, emptyOutDir: true, target: 'es2022', minify: false, modulePreload: false } })
    await assets(dir); console.log(`built ${version} ${vite.version}`)
  } catch (error) { console.log(`BUILD FAILED ${version}: ${String(error).slice(0, 800)}`) }
}
if (only.includes('wp')) try {
  const dir = join(out, 'wp')
  const req = createRequire(join(at, 'wp/package.json'))
  const webpack = req('webpack')
  const config = { mode: 'development', devtool: false, context: src, entry: './main.js', target: 'web', experiments: { outputModule: true, topLevelAwait: true }, output: { path: dir, filename: 'main.js', module: true, publicPath: 'auto' },
    resolve: { alias: Object.fromEntries(Object.entries(aliases).filter(([n]) => !n.startsWith('node:')).map(([n, to]) => [`${n}$`, to])), modules: [join(orivon, 'node_modules'), 'node_modules'] },
    resolveLoader: { modules: [join(orivon, 'node_modules')] },
    module: { rules: [{ test: /\.[cm]?[jt]sx?$/, enforce: 'post', use: 'orivon-shim/webpack' }] },
    plugins: [new webpack.NormalModuleReplacementPlugin(/^node:/, (r) => { r.request = aliases[r.request] ?? r.request })] }
  await new Promise((resolve, reject) => webpack(config, (error, stats) => error || stats.hasErrors() ? reject(error ?? new Error(stats.toString('errors-only').slice(0, 800))) : resolve()))
  writeFileSync(join(dir, 'index.html'), '<!doctype html><html><head><title>spawn bundle</title><script type="module" src="./main.js"></script></head><body></body></html>')
  await assets(dir); console.log(`built wp ${req('webpack/package.json').version}`)
} catch (error) { console.log(`BUILD FAILED wp: ${String(error).slice(0, 800)}`) }
if (only.includes('es')) try {
  const dir = join(out, 'es')
  const { orivonShimPlugin } = await import(pathToFileURL(own.resolve('orivon-shim')).href)
  await own('esbuild').build({ entryPoints: [join(src, 'main.js')], bundle: true, platform: 'browser', format: 'esm', target: 'es2022', outfile: join(dir, 'main.js'), absWorkingDir: orivon, plugins: [orivonShimPlugin()], logLevel: 'silent' })
  writeFileSync(join(dir, 'index.html'), '<!doctype html><html><head><title>spawn bundle</title><script type="module" src="./main.js"></script></head><body></body></html>')
  await assets(dir); console.log('built es')
} catch (error) { console.log(`BUILD FAILED es: ${String(error).slice(0, 800)}`) }
