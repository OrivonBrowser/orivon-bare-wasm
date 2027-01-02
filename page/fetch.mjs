#!/usr/bin/env node
// fetch.mjs [<name>]...: puts the pinned sources of page/deps.json into page/src/<name>, as published. A folder that is there at its pin is left alone.
import { execFileSync } from 'node:child_process'
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'

const page = fileURLToPath(new URL('./', import.meta.url))
const { addons, libraries } = JSON.parse(readFileSync(join(page, 'deps.json'), 'utf8'))
const pins = { ...addons, ...libraries }
const names = process.argv.slice(2)
for (const name of names.length === 0 ? Object.keys(pins) : names) {
  const pin = pins[name]
  if (pin === undefined) throw new Error(`page/deps.json has no ${name}`)
  const folder = join(page, 'src', name)
  const said = join(folder, '.pinned')
  if (existsSync(said) && readFileSync(said, 'utf8') === pin.commit) { console.log(`${name}: there already`); continue }
  rmSync(folder, { recursive: true, force: true })
  mkdirSync(folder, { recursive: true })
  const archive = `${folder}.tgz`
  try {
    execFileSync('curl', ['-sSfL', '--retry', '4', '-m', '300', '-o', archive, `https://codeload.github.com/${pin.repo}/tar.gz/${pin.commit}`])
  } catch {
    // Some networks refuse the archive of a repository and still let git read it.
    const clone = `${folder}.git`
    rmSync(clone, { recursive: true, force: true })
    execFileSync('git', ['init', '-q', '--bare', clone])
    execFileSync('git', ['-C', clone, 'fetch', '-q', '--depth', '1', `https://github.com/${pin.repo}`, pin.commit])
    execFileSync('git', ['-C', clone, 'archive', '-o', archive, '--format=tar.gz', '--prefix=source/', pin.commit])
    rmSync(clone, { recursive: true })
  }
  execFileSync('tar', ['xzf', archive, '-C', folder, '--strip-components=1'])
  rmSync(archive)
  writeFileSync(said, pin.commit)
  console.log(`${name}: ${pin.ref} (${pin.commit.slice(0, 8)})`)
}
