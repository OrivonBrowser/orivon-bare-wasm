// What the specs of the plugin share: made-up projects in temporary folders.
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { dirname, join } from 'node:path'
import { after } from 'node:test'
import { sourcesOf } from './sources.mjs'

const made = []
after(() => { for (const dir of made) rmSync(dir, { recursive: true, force: true }) })

export function write (dir, files) {
  for (const [path, text] of Object.entries(files)) {
    mkdirSync(dirname(join(dir, path)), { recursive: true })
    writeFileSync(join(dir, path), text)
  }
}

export function folder (files = {}) {
  const dir = mkdtempSync(join(tmpdir(), 'bare-plugin-'))
  made.push(dir)
  write(dir, files)
  return dir
}

/** A `PluginApp` over `dir`. */
export function appOf (dir, over = {}) {
  let read
  return {
    dir,
    mode: 'build',
    options: {},
    env: {},
    address: '/orivon-plugins/orivon-bare-wasm/',
    appPath: '/orivon/app/.orivon/install/app',
    electron: { main: 'main.js', processes: [] },
    scratch: join(dir, '.orivon/plugins/orivon-bare-wasm'),
    limits: { concurrentSockets: 512, defaultConcurrentSockets: 64 },
    sources: () => (read ??= sourcesOf(dir)),
    ...over
  }
}
