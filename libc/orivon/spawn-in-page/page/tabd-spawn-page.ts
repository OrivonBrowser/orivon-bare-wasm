// The same cases in a tab: the page script of the fixture app, which the spec beside it asks for one group at a time.
import * as cp from 'child_process'
import * as fs from 'fs'
import * as path from 'path'
import * as programs from 'orivon-node-shim/programs'
import { groups } from './tabd-spawn-cases/index.mjs'

let lines: string[] = []
const run = async (group: string): Promise<void> => {
  lines = []
  const dir = `/orivon/app/rs-${group}`
  await fs.promises.rm(dir, { recursive: true, force: true })
  await fs.promises.mkdir(dir, { recursive: true })
  await (groups as Record<string, (h: unknown) => Promise<void>>)[group]?.({ cp, fs, path, kid: '/kid.wasm', programs, sh: '/dash.wasm', dir, out: (line: string) => { lines.push(line); console.log(`case ${line.slice(0, 200)}`) } })
}
;(globalThis as unknown as { rowspawn: unknown }).rowspawn = { run, lines: () => lines }

// What a page leaves behind when it goes: programs that write a byte each 100 ms, and how to tell that they still do.
const beats = async (kind: string): Promise<string> => {
  const file = `/orivon/app/beat-${kind}`
  await fs.promises.rm(file, { force: true })
  const args = ['beat', file, '600']
  const sha256 = [...new Uint8Array(await crypto.subtle.digest('SHA-256', await (await fetch('/kid.wasm')).arrayBuffer()))].map((b) => b.toString(16).padStart(2, '0')).join('')
  const run = cp as unknown as Record<string, (...all: unknown[]) => any>
  if (kind === 'spawn') run['spawn']!('/kid.wasm', args)
  if (kind === 'ignore') run['spawn']!('/kid.wasm', args, { stdio: 'ignore' }).unref()
  if (kind === 'detached') run['spawn']!('/kid.wasm', args, { stdio: 'ignore', detached: true }).unref()
  if (kind === 'orphan') run['spawn']!('/kid.wasm', ['orphanbeat', file, '600'])
  if (kind === 'exec') run['exec']!(`/kid.wasm beat ${file} 600`, () => {})
  if (kind === 'shell') run['exec']!(`i=0; while [ $i -lt 600 ]; do printf . >> ${file}; sleep 0.1; i=$((i+1)); done`, () => {})
  if (kind === 'inpage') run['spawn']!('/kid.wasm', args, { inPage: { sha256 } })
  if (kind === 'node') run['spawn']!('node', ['-e', `const fs = require('fs'); setInterval(() => fs.appendFileSync('${file}', '.'), 100)`])
  if (kind === 'family') run['spawn']!('/kid.wasm', ['family', '60000'])
  for (let i = 0; i < 300; i++) {
    try { if ((await fs.promises.stat(file)).size > 1) return 'beating' } catch {}
    await new Promise((resolve) => setTimeout(resolve, 100))
  }
  return 'never beat'
}
const size = async (kind: string): Promise<number> => { try { return (await fs.promises.stat(`/orivon/app/beat-${kind}`)).size } catch { return 0 } }
/** Bytes written in two seconds. */
const growth = async (kind: string): Promise<number> => { const from = await size(kind); await new Promise((resolve) => setTimeout(resolve, 2000)); return await size(kind) - from }
Object.assign((globalThis as unknown as { rowspawn: object }).rowspawn, { beats, growth })
