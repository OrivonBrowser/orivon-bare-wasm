// The site of bundlers-build.mjs, served and run once for each bundler.
import { it } from 'vitest'
import type { Page } from 'playwright'
import { execFileSync } from 'node:child_process'
import { mkdtempSync, readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { launchElectron } from '../support/launch-electron.mjs'
import { HERMETIC_RESOLVER } from '../support/smoke-helpers.mjs'
import { closeElectronApp, navigateToFixture, waitForPageGlobal } from '../support/e2e-helpers.js'
import { serveApp } from './pinned-app.js'

const OUT = process.env['SPAWN_IN_PAGE_OUT'] ?? ''

it.skipIf(OUT === '' || !(process.env['SPAWN_IN_PAGE_GROUPS'] ?? '').split(' ').includes('bundlers'))('runs each bundler\'s site', async () => {
  const out = mkdtempSync(join(tmpdir(), 'spawn-bundles-'))
  const lines: string[] = []
  const say = (line: string): void => { lines.push(line); console.log(`BUNDLE ${line}`); writeFileSync(`${OUT}/bundlers.out`, lines.join('\n') + '\n') }
  say(execFileSync(process.execPath, [fileURLToPath(new URL('./bundlers-build.mjs', import.meta.url)), process.cwd(), out], { encoding: 'utf8', timeout: 400_000 }))
  for (const name of readdirSync(out)) {
    const app = await launchElectron({ appPath: '.', args: [HERMETIC_RESOLVER] })
    try {
      const dir = join(out, name)
      const files: Record<string, Uint8Array> = Object.fromEntries(readdirSync(dir, { recursive: true, encoding: 'utf8' }).filter((one) => statSync(join(dir, one)).isFile()).map((one) => [`/${one}`, new Uint8Array(readFileSync(join(dir, one)))]))
      files['/kid.wasm'] = new Uint8Array(readFileSync(process.env['SPAWN_IN_PAGE_KID'] as string))
      const origin = `https://spawn-${name}.orivon.test`
      await serveApp(app, origin, { orivonApiVersion: 0, id: `app.orivon.spawn-${name}`, name: 'spawn bundle', version: '1.0.0', entry: 'index.html', assets: Object.keys(files).map((path) => path.slice(1)).filter((path) => path !== 'index.html'), crossOriginIsolated: true, capabilities: { fs: { quotaBytes: 1024 ** 3 } } }, 'fs', files, [], [])
      const view = await navigateToFixture(app, `${origin}/`, 'spawn bundle') as unknown as Page
      view.on('console', (m) => { console.log(`[${name}] ${m.type()} ${m.text().slice(0, 300)}`) })
      view.on('pageerror', (e) => { say(`${name} PAGE ERROR ${String(e).slice(0, 300)}`) })
      try {
        await waitForPageGlobal(view as never, 'go', 30_000)
        for (const line of await view.evaluate(async () => await (globalThis as any).go()) as string[]) say(`${name} ${line}`)
      } catch (error) { say(`${name} FAILED ${String(error).slice(0, 300)}`) }
    } finally { await closeElectronApp(app) }
  }
}, 900_000)
