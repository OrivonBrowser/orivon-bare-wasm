// The cases on Linux, under Node: node linux.mjs <group> <program> <folder>.
import * as cp from 'node:child_process'
import * as fs from 'node:fs'
import * as path from 'node:path'
const [group, kid, dir] = process.argv.slice(2)
const run = (await import(`./cases/${group}.mjs`)).default
await run({ cp, fs, path, kid, sh: '/bin/sh', dir, out: (line) => { fs.writeSync(1, line + '\n') } })
process.exit(0)
