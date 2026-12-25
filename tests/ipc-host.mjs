// ipc-host.mjs <folder> <program.wasm> [args]: runs a program on the host, with <folder> as its `/` and the host's own end of the stream at its
// descriptor 3 here. It says what ipc-host.c says, then sends bytes that count and checks that the same come back.
import { createRequire } from 'node:module'
import { mkdtempSync, readFileSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'

const host = process.env.SHIM
if (!host) throw new Error('SHIM names a checkout of orivon-shim')
const esbuild = createRequire(join(host, 'package.json'))('esbuild')
const { buildGuest } = await import(pathToFileURL(join(host, 'src/shim/wasix/tests/support/guest-bundle.mjs')).href)
const built = mkdtempSync(join(tmpdir(), 'bare-ipc-'))
process.on('exit', () => rmSync(built, { recursive: true, force: true }))
const outfile = join(built, 'harness.mjs')
await esbuild.build({ entryPoints: [join(host, 'src/shim/wasix/tests/support/run-program.ts')], bundle: true, platform: 'node', format: 'esm', target: 'es2022', outfile, logLevel: 'error', absWorkingDir: host })
const { runProgram } = await import(pathToFileURL(outfile).href)

const [dir, file, ...args] = process.argv.slice(2)
const SIZE = 3 * 1024 * 1024
const text = (bytes) => new TextDecoder().decode(bytes)
let talked
const result = await runProgram(new Uint8Array(readFileSync(file)), {
  guestSource: await buildGuest(esbuild),
  args: ['bare', ...args],
  dir,
  ipc: true,
  stdout: (data) => { process.stdout.write(data) },
  stderr: (data) => { process.stderr.write(data) },
  onStart: ({ ipc }) => { talked = talk(ipc) }
})
await talked
console.log(`the program ended with ${result.code ?? `signal ${result.signal}`}`)
process.exit(0)

async function talk (ipc) {
  await ipc.write(new TextEncoder().encode('ping'))
  console.log(`from the program: ${text(await ipc.read(4096))}`)
  const sent = Uint8Array.from({ length: SIZE }, (_, i) => (i * 31 + (i >> 8)) & 255)
  const writing = ipc.write(sent).then(() => ipc.end())
  let at = 0
  let right = true
  while (at < SIZE) {
    const part = await ipc.read(65536)
    if (part.length === 0) break
    for (const byte of part) right &&= byte === sent[at++]
  }
  await writing
  console.log(`${at} bytes came back ${right ? 'as they were sent' : 'changed'}`)
  console.log(`then ${(await ipc.read(4096)).length} bytes: the program closed its end`)
}
