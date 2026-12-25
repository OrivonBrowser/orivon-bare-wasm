#!/usr/bin/env node
// compare.mjs <before.json> <after.json>: two results of suite.mjs, test by test.
import { readFileSync } from 'node:fs'
const [a, b] = process.argv.slice(2).map((f) => JSON.parse(readFileSync(f, 'utf8')))
const groups = {}
for (const name of new Set([...Object.keys(a), ...Object.keys(b)])) {
  const key = `${a[name]?.state ?? 'absent'} -> ${b[name]?.state ?? 'absent'}`
  ;(groups[key] ??= []).push(name)
}
for (const [key, names] of Object.entries(groups).sort()) {
  console.log(`## ${key}: ${names.length}`)
  if (key !== 'pass -> pass') for (const n of names.sort()) console.log(`${n}\t${(b[n] ?? a[n]).reason.slice(0, 170)}`)
}
