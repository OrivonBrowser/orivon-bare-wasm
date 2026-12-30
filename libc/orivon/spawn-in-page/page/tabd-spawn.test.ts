// Runs the spawn cases in an Orivon tab and writes each group's lines to SPAWN_IN_PAGE_OUT.
import { it } from 'vitest'
import type { Page } from 'playwright'
import { writeFileSync } from 'node:fs'
import { launchElectron } from '../support/launch-electron.mjs'
import { HERMETIC_RESOLVER } from '../support/smoke-helpers.mjs'
import { closeElectronApp, navigateToFixture, waitForPageGlobal } from '../support/e2e-helpers.js'
import { ORIGIN, serveSite } from './tabd-spawn-site.js'

const OUT = process.env['SPAWN_IN_PAGE_OUT'] ?? ''

it.skipIf(OUT === '')('runs the spawn cases', async () => {
  const groups = (process.env['SPAWN_IN_PAGE_GROUPS'] ?? '').split(' ').filter((group) => group !== '' && group !== 'life' && group !== 'bundlers')
  const app = await launchElectron({ appPath: '.', args: [HERMETIC_RESOLVER] })
  try {
    await serveSite(app)
    let view = await navigateToFixture(app, `${ORIGIN}/`, 'spawn in page') as unknown as Page
    await waitForPageGlobal(view as never, 'rowspawn')
    view.on('console', (m) => { console.log(`[page] ${m.type()} ${m.text().slice(0, 300)}`) })
    view.on('pageerror', (e) => { console.log(`PAGE ERROR ${String(e).slice(0, 600)}`) })
    for (const group of groups) {
      let end = 'DONE'
      try {
        await view.evaluate(async (g) => { await (globalThis as any).rowspawn.run(g) }, group)
      } catch (error) { end = `FAILED ${String(error).slice(0, 600)}` }
      let lines: string[] = []
      try { lines = await view.evaluate(() => (globalThis as any).rowspawn.lines()) } catch (error) { end += ` NO LINES ${String(error).slice(0, 200)}` }
      writeFileSync(`${OUT}/${group}.out`, lines.map((l) => l + '\n').join(''))
      writeFileSync(`${OUT}/${group}.end`, end + '\n')
      console.log(`GROUP ${group} ${end}`)
      await view.reload()
      await waitForPageGlobal(view as never, 'rowspawn')
    }
  } finally { await closeElectronApp(app) }
}, 1_500_000)
