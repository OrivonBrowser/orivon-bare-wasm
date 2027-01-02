// storage-bridge.mjs <folder> <bare.wasm> <script>: runs the program on the host with <folder> as its `/`, its descriptor 3 joined to this
// process's stdin and stdout. Needs SHIM, as scripts/run.sh does.
import { createRequire } from 'node:module'
import { mkdtempSync, readFileSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'

const host = process.env.SHIM
if (!host) throw new Error('SHIM names a checkout of orivon-shim')
const esbuild = createRequire(join(host, 'package.json'))('esbuild')
const { buildGuest } = await import(pathToFileURL(join(host, 'src/shim/wasix/tests/support/guest-bundle.mjs')).href)
const built = mkdtempSync(join(tmpdir(), 'storage-bridge-'))
process.on('exit', () => rmSync(built, { recursive: true, force: true }))
const outfile = join(built, 'harness.mjs')
await esbuild.build({ entryPoints: [join(host, 'src/shim/wasix/tests/support/run-program.ts')], bundle: true, platform: 'node', format: 'esm', target: 'es2022', outfile, logLevel: 'error', absWorkingDir: host })
const { runProgram } = await import(pathToFileURL(outfile).href)

const [dir, file, script] = process.argv.slice(2)
const result = await runProgram(new Uint8Array(readFileSync(file)), {
  guestSource: await buildGuest(esbuild),
  args: ['bare', script],
  dir,
  unmarked: true,
  ipc: true,
  stdout: (data) => { process.stderr.write(data) },
  stderr: (data) => { process.stderr.write(data) },
  onStart: ({ ipc }) => {
    let writing = Promise.resolve()
    process.stdin.on('data', (chunk) => {
      process.stdin.pause()
      writing = writing.then(() => ipc.write(new Uint8Array(chunk))).then(() => { process.stdin.resume() })
    })
    process.stdin.on('end', () => { writing.then(() => ipc.end()) })
    void (async () => {
      for (;;) {
        const part = await ipc.read(1 << 20)
        if (part.length === 0) break
        if (!process.stdout.write(Buffer.from(part))) await new Promise((resolve) => process.stdout.once('drain', resolve))
      }
    })()
  }
})
process.exit(result.code ?? 1)
