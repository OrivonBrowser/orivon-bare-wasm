// skips.mjs <folder> <package>: marks as skipped the tests of skips.txt that end a whole file in bare.wasm, so that the rest can be counted.
// Every one is printed, and run.sh never passes with one.
import { readFileSync, readdirSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'

const [folder, name] = process.argv.slice(2)
const wanted = readFileSync(process.env.SKIPS || new URL('./skips.txt', import.meta.url), 'utf8').split('\n')
  .filter((line) => line !== '' && !line.startsWith('#')).map((line) => line.split(' | ')).filter(([of]) => of === name)
const files = ['test.js', ...readdirSync(folder, { recursive: true }).filter((file) => /^test\/[^/]+\.js$/.test(file))]
for (const [, title, reason] of wanted) {
  let found = 0
  for (const file of files) {
    const before = readFileSync(join(folder, file), 'utf8')
    const after = before.replaceAll(new RegExp(`^test\\((?=['"]${title.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}['"])`, 'gm'), () => { found++; return 'test.skip(' })
    if (after !== before) writeFileSync(join(folder, file), after)
  }
  console.log(found > 0 ? `skipped "${title}": ${reason}` : `NO SUCH TEST "${title}"`)
}
