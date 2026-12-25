// The runtime over orivon-shim's own child_process, in Node's Workers: the specs of `shim/` run by the shim's vitest, with the
// shim's aliases. Set SHIM to a checkout of orivon-shim with its modules installed.
import assert from 'node:assert/strict'
import { spawnSync } from 'node:child_process'
import { existsSync, readFileSync, symlinkSync, writeFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { test } from 'node:test'
import { fileURLToPath } from 'node:url'
import { folder } from './support.mjs'

const shim = process.env.SHIM === undefined ? undefined : resolve(process.env.SHIM)
const here = fileURLToPath(new URL('./shim/', import.meta.url))
const runtime = fileURLToPath(new URL('../../plugin/runtime/', import.meta.url))

test('Sidecar over the shim\'s spawn: IPC both ways, the last output, a refused start and kill', { skip: shim === undefined ? 'set SHIM to a checkout of orivon-shim to run it' : false }, () => {
  const vitest = join(shim, 'node_modules/.bin/vitest')
  assert.ok(existsSync(vitest), `${vitest} is not there`)
  const dir = folder()
  for (const [from, to] of [['config.ts.in', 'vitest.config.ts'], ['sidecar.ts.in', 'sidecar.test.ts']]) {
    writeFileSync(join(dir, to), readFileSync(join(here, from), 'utf8').replaceAll('@SHIM@', shim).replaceAll('@RUNTIME@', runtime))
  }
  symlinkSync(join(shim, 'node_modules'), join(dir, 'node_modules'))
  writeFileSync(join(dir, 'package.json'), '{"type":"module"}\n')
  const run = spawnSync(vitest, ['run', '--config', 'vitest.config.ts'], { cwd: dir, encoding: 'utf8', timeout: 300_000 })
  assert.equal(run.status, 0, `${run.stdout}\n${run.stderr}`)
  console.log(run.stdout.split('\n').filter((line) => /Tests\s+\d/.test(line)).join('\n'))
})
