// suites.mjs <folder>: puts each add-on of this group at its pin, with its own tests and their dependencies, into <folder>/<name>.
// The package comes from npm; test.js and what it names come from the repository at the pinned commit.
import { execFile } from 'node:child_process'
import { existsSync, mkdirSync, readFileSync, statSync, writeFileSync } from 'node:fs'
import { dirname, join, posix, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { promisify } from 'node:util'

const run = promisify(execFile)
const root = fileURLToPath(new URL('../../', import.meta.url))
const { addons } = JSON.parse(readFileSync(join(root, 'deps.json'), 'utf8'))
const out = resolve(process.argv[2])
const names = ['fs', 'os', 'posix', 'tty', 'signals', 'subprocess', 'thread', 'channel', 'broadcast-channel', 'inspector', 'repl'].map((name) => `bare-${name}`)
names.push('fs-native-extensions')

async function get (url) {
  for (let attempt = 0; attempt < 4; attempt++) {
    const answer = await fetch(url).catch(() => null)
    if (answer?.ok) return Buffer.from(await answer.arrayBuffer())
    if (answer?.status === 404) return null
  }
  throw new Error(`no answer: ${url}`)
}

// Every relative path a file names: what it requires or imports, and the test/ paths it hands to path.join and the like.
function references (file, source) {
  const found = []
  source = source.replace(/(['"])\s*\+\s*\1/g, '') // a specifier written as two literals
  if (file.endsWith('.json')) for (const [, spec] of source.matchAll(/"(\.\.?\/[^"]*)"/g)) found.push(posix.join(posix.dirname(file), spec))
  for (const [, spec] of source.matchAll(/(?:require(?:\.\w+)*\(|import\(|from\s|import\s)\s*['"](\.\.?\/[^'"]*|\.\.?)['"]/g)) found.push(posix.join(posix.dirname(file), spec))
  for (const [, spec] of source.matchAll(/['"](?:\.\/)?(test\/[^'"\\]+)['"]/g)) found.push(posix.normalize(spec))
  return found
}

async function suite (name) {
  const { repo, commit, ref } = addons[name]
  const folder = join(out, name)
  mkdirSync(folder, { recursive: true })
  writeFileSync(join(out, `${name}.tgz`), await get(`https://registry.npmjs.org/${name}/-/${name}-${ref.slice(1)}.tgz`))
  await run('tar', ['xzf', join(out, `${name}.tgz`), '-C', folder, '--strip-components=1'])
  const raw = `https://raw.githubusercontent.com/${repo}/${commit}`
  writeFileSync(join(folder, 'test.js'), await get(`${raw}/test.js`))
  const queue = ['test.js']
  const seen = new Set(queue)
  while (queue.length > 0) {
    const file = queue.shift()
    for (const reference of references(file, readFileSync(join(folder, file), 'utf8'))) {
      const base = reference.replace(/\/$/, '')
      if (base.startsWith('..')) continue
      for (const candidate of [base, `${base}.js`, `${base}.cjs`, `${base}.mjs`, `${base}.json`, `${base}/index.js`, `${base}/package.json`]) {
        const path = join(folder, candidate)
        if (!existsSync(path)) {
          const body = await get(`${raw}/${candidate}`)
          if (body === null) continue
          mkdirSync(dirname(path), { recursive: true })
          writeFileSync(path, body)
        } else if (!statSync(path).isFile()) continue
        if (!seen.has(candidate) && /\.([cm]?js|json)$/.test(candidate)) queue.push(candidate)
        seen.add(candidate)
      }
    }
  }
  // Git keeps no empty folder, and the tests write into this one.
  if (existsSync(join(folder, 'test'))) mkdirSync(join(folder, 'test/fixtures'), { recursive: true })
  // Its dependencies are add-ons too, and only the linked version of one answers.
  await run('node', [join(root, 'tests/pin-linked.mjs'), folder])
  await run('npm', ['install', '--no-audit', '--no-fund', '--ignore-scripts'], { cwd: folder })
  await run('node', [join(root, 'tests/pin-linked.mjs'), '--check', folder])
  console.log(`${name}: ${seen.size} files of its tests`)
}

const todo = [...names]
await Promise.all([1, 2, 3, 4].map(async () => { while (todo.length > 0) await suite(todo.shift()) }))
