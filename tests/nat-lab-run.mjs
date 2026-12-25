#!/usr/bin/env node
// The host's runner for nat-lab.sh. scripts/run.sh runs a program over loopback only and drops a datagram's TTL, and a punch through a
// NAT needs both: this one gives the program orivon.net over the sockets of the network namespace it is in.
//   nat-lab-run.mjs --build <folder>                                       builds the host of the shim in SHIM into <folder>
//   nat-lab-run.mjs <folder> <dir that is the program's /> <program.wasm> [args]
import { createSocket } from 'node:dgram'
import { lookup } from 'node:dns/promises'
import { readFileSync, writeFileSync } from 'node:fs'
import { createRequire } from 'node:module'
import { join, resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

if (process.argv[2] === '--build') {
  const out = resolve(process.argv[3])
  const shim = resolve(process.env.SHIM)
  const esbuild = createRequire(join(shim, 'package.json'))('esbuild')
  const support = join(shim, 'src/shim/wasix/tests/support')
  const { buildGuest } = await import(pathToFileURL(join(support, 'guest-bundle.mjs')).href)
  await esbuild.build({ entryPoints: [join(support, 'run-program.ts')], bundle: true, platform: 'node', format: 'esm', target: 'es2022', outfile: join(out, 'harness.mjs'), logLevel: 'error', absWorkingDir: shim })
  writeFileSync(join(out, 'guest.js'), await buildGuest(esbuild))
  process.exit(0)
}

async function udpBind ({ port }) {
  const raw = createSocket('udp4')
  await new Promise((resolve, reject) => { raw.once('error', reject); raw.bind(port, '0.0.0.0', resolve) })
  let incoming
  const readable = new ReadableStream({ start (controller) { incoming = controller } })
  raw.on('message', (data, from) => incoming.enqueue({ data: new Uint8Array(data), address: from.address, port: from.port, family: 'IPv4' }))
  raw.on('error', (error) => incoming.error(error))
  // Writes come one at a time, so a TTL set for a datagram holds for that one only.
  const writable = new WritableStream({
    write: (datagram) => new Promise((resolve, reject) => {
      if (datagram.ttl !== undefined) raw.setTTL(datagram.ttl)
      raw.send(datagram.data, datagram.port, datagram.address, (error) => {
        if (datagram.ttl !== undefined) raw.setTTL(64)
        if (error) reject(error); else resolve()
      })
    })
  })
  return { id: 'udp', closed: new Promise(() => {}), close: async () => { raw.close() }, readable, writable, localAddress: '0.0.0.0', localPort: raw.address().port, droppedInbound: 0, droppedOutbound: 0, refusals: new ReadableStream() }
}
const none = async () => { throw new Error('nat-lab has no TCP') }
const socketNet = { udpBind, connect: none, listen: none, lookup: async ({ hostname }) => (await lookup(hostname, { all: true })).map(({ address, family }) => ({ address, family: family === 6 ? 'IPv6' : 'IPv4' })) }

const [host, dir, program, ...args] = process.argv.slice(2)
const { runProgram, InputQueue } = await import(pathToFileURL(join(resolve(host), 'harness.mjs')).href)
const stdin = new InputQueue()
stdin.end()
const write = (stream) => (data) => new Promise((resolve) => { stream.write(data, () => resolve()) })
const result = await runProgram(new Uint8Array(readFileSync(program)), {
  dir, args: [program, ...args], guestSource: readFileSync(join(resolve(host), 'guest.js'), 'utf8'), socketNet, stdin, stdout: write(process.stdout), stderr: write(process.stderr)
})
process.exit(result.signal === null ? result.code : 128 + result.signal)
