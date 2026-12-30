// What a page's programs do when the page is loaded anew, goes elsewhere, or another page of the site stays open.
import { it } from 'vitest'
import type { Page } from 'playwright'
import { writeFileSync } from 'node:fs'
import { launchElectron } from '../support/launch-electron.mjs'
import { HERMETIC_RESOLVER } from '../support/smoke-helpers.mjs'
import { clickAddressBarRetrying, closeElectronApp, navigateToFixture, shellTabViews } from '../support/e2e-helpers.js'
import { findChrome } from '../support/smoke-helpers.mjs'
import { openTab } from '../support/search-engine-ui-support.js'
import { ORIGIN, serveSite } from './tabd-spawn-site.js'

const OUT = process.env['SPAWN_IN_PAGE_OUT'] ?? ''
const KINDS = ['spawn', 'ignore', 'detached', 'orphan', 'exec', 'shell', 'inpage', 'node']

it.skipIf(OUT === '' || !(process.env['SPAWN_IN_PAGE_GROUPS'] ?? '').split(' ').includes('life'))('tells what is left behind', async () => {
  const app = await launchElectron({ appPath: '.', args: [HERMETIC_RESOLVER] })
  const lines: string[] = []
  const say = (line: string): void => { lines.push(line); console.log(`LIFE ${line}`); writeFileSync(`${OUT}/life.out`, lines.join('\n') + '\n') }
  try {
    await serveSite(app)
    const view = await navigateToFixture(app, `${ORIGIN}/`, 'spawn in page') as unknown as Page
    const page = view as any
    // Polled here: a tab behind another draws no frames, which is what Playwright's own wait goes by.
    const ready = async (on: Page): Promise<void> => {
      for (let i = 0; i < 600; i++) {
        if (await on.evaluate(() => (globalThis as any).rowspawn !== undefined).catch(() => false)) return
        await new Promise((resolve) => setTimeout(resolve, 100))
      }
      throw new Error('the page never came')
    }
    const beats = async (on: Page, kind: string): Promise<string> => await on.evaluate(async (k) => await (globalThis as any).rowspawn.beats(k), kind)
    const growth = async (on: Page, kind: string): Promise<number> => await on.evaluate(async (k) => await (globalThis as any).rowspawn.growth(k), kind)
    await ready(view)
    for (const kind of process.env['SPAWN_IN_PAGE_SKIP_ALONE'] === '1' ? [] : KINDS) {
      const started = await beats(view, kind)
      await page.reload()
      await ready(view)
      await new Promise((resolve) => setTimeout(resolve, 3000))
      say(`alone, reloaded: ${kind} ${started} then ${(await growth(view, kind)) > 4 ? 'goes on' : 'ended'}`)
    }
    // A second page of the site, to see what goes on when the first goes.
    const chrome = findChrome(app)
    await openTab(app, chrome)
    await clickAddressBarRetrying(chrome, `${ORIGIN}/`)
    let other: Page | undefined
    for (let i = 0; i < 100 && other === undefined; i++) {
      other = (await shellTabViews(app, chrome as never)).find((one) => one !== view && one.url() === `${ORIGIN}/`)
      await new Promise((resolve) => setTimeout(resolve, 100))
    }
    if (other === undefined) { say('no second page'); return }
    other.on('console', (m) => { console.log(`[other] ${m.type()} ${m.text().slice(0, 300)}`) })
    other.on('pageerror', (e) => { say(`other PAGE ERROR ${String(e).slice(0, 300)}`) })
    try { await ready(other) } catch { say(`second page not ready: ${(await shellTabViews(app, chrome as never)).map((one) => one.url()).join(' ')} ${await other.evaluate(() => `${location.href} ${document.title} ${document.body?.innerText.slice(0, 200)} ${String(crossOriginIsolated)}`)}`); return }
    for (const kind of KINDS) {
      const started = await beats(view, kind)
      await page.reload()
      try { await ready(view) } catch {
        say(`after ${kind}: first page not ready: ${await page.evaluate(() => `${location.href} ${document.readyState} [${document.title}] ${document.body?.innerText.slice(0, 200)} ${String(crossOriginIsolated)} ${typeof (globalThis as any).rowspawn} ${String((globalThis as any).orivon !== undefined)}`)}; urls ${(await shellTabViews(app, chrome as never)).map((one) => one.url()).join(' ')}; same ${String(other === view)}`)
        return
      }
      await new Promise((resolve) => setTimeout(resolve, 3000))
      say(`two pages, first reloaded: ${kind} ${started} then ${(await growth(other, kind)) > 4 ? 'goes on' : 'ended'}`)
    }
    for (const kind of KINDS) {
      const started = await beats(view, kind)
      await page.goto('about:blank')
      await new Promise((resolve) => setTimeout(resolve, 3000))
      say(`two pages, first gone elsewhere: ${kind} ${started} then ${(await growth(other, kind)) > 4 ? 'goes on' : 'ended'}`)
      await page.goto(`${ORIGIN}/`)
      await ready(view)
    }
    for (const kind of KINDS) await beats(other, `${kind}`)
    await other.close()
    await page.goto('about:blank')
    await new Promise((resolve) => setTimeout(resolve, 3000))
    await page.goto(`${ORIGIN}/`)
    await ready(view)
    for (const kind of KINDS) say(`every page gone: ${kind} ${(await growth(view, kind)) > 4 ? 'goes on' : 'ended'}`)
  } finally { await closeElectronApp(app) }
}, 900_000)
