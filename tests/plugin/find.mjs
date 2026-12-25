#!/usr/bin/env node
// find.mjs <folder>: prints what the plugin finds as the workers of the app in a folder.
import { existsSync, readFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { findWorkers } from '../../plugin/workers.js'
import { sourcesOf } from './sources.mjs'

const dir = resolve(process.argv[2] ?? '.')
const json = (name) => (existsSync(join(dir, name)) ? JSON.parse(readFileSync(join(dir, name), 'utf8')) : {})
const orivon = json('orivon.json')
const main = orivon.electron?.main ?? json('package.json').main
const electron = main === undefined ? undefined : { main, preload: orivon.electron?.preload, processes: orivon.electron?.processes ?? [] }
const all = sourcesOf(dir)
const found = findWorkers({ dir, options: orivon.plugins?.['orivon-bare-wasm'] ?? {}, electron, sources: () => all })
for (const finding of found.findings) console.log(`${finding.level}: ${finding.file}: ${finding.what}`)
console.log(JSON.stringify({ named: found.named, guessed: found.guessed }))
