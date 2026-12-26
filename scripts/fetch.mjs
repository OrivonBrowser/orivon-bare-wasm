#!/usr/bin/env node
// fetch.mjs <name>...: puts the pinned source of each name in deps.json into src/<name>, with the patches of patches/<name>/ applied in order.
// A source is a commit of a repository on GitHub, or, with a `url`, a zip archive with one folder in it, whose `sha256` must be the one of deps.json.
// A folder that is there already is left alone; --fresh removes it first. --stock applies no patch.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { readPack } from './more.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
// With BW_MORE, the pins and patches of a pack are there too.
const pack = readPack(root)
const { deps } = pack
const { workspaces } = JSON.parse(readFileSync(join(root, 'bare/package.json'), 'utf8'))
const args = process.argv.slice(2)
const fresh = args.includes('--fresh')
const stock = args.includes('--stock')
for (const name of args.filter((arg) => !arg.startsWith('--'))) {
  const dep = deps.libraries[name] ?? deps.addons[name]
  if (dep === undefined) throw new Error(`deps.json has no ${name}`)
  const folder = join(root, 'src', name)
  if (fresh) rmSync(folder, { recursive: true, force: true })
  // What npm laid inside a workspace's folder (an add-on, bare or bare-sidecar) went with it: without this file build.sh installs again.
  if (fresh && workspaces.includes(name)) rmSync(join(root, 'src/node_modules/.from-lock'), { force: true })
  if (existsSync(folder)) { console.log(`${name}: there already`); continue }
  if (dep.path !== undefined) cpSync(dep.path, folder, { recursive: true, preserveTimestamps: true })
  else if (dep.url === undefined) fetchCommit(dep, folder)
  else fetchArchive(dep, folder)
  const patches = pack.patches(name)
  const list = !stock && existsSync(patches) ? readdirSync(patches).filter((file) => file.endsWith('.patch')).sort() : []
  // A repository of its own, so that `git diff` in the folder shows what a new patch would hold.
  const git = (...rest) => execFileSync('git', ['-C', folder, '-c', 'user.name=build', '-c', 'user.email=build@localhost', ...rest], { stdio: ['ignore', 'ignore', 'inherit'] })
  const pinned = dep.commit ?? dep.sha256
  git('init', '-q')
  git('add', '-Af')
  git('commit', '-qm', `${dep.repo ?? dep.url ?? dep.within} ${pinned}`)
  for (const patch of list) {
    git('apply', '--index', join(patches, patch))
    git('commit', '-qm', patch)
  }
  writeFileSync(join(folder, '.git', 'pinned'), pinned)
  console.log(`${name}: ${dep.ref ?? dep.within} (${pinned.slice(0, 8)}), ${list.length} patches`)
}

function fetchCommit (dep, folder) {
  mkdirSync(folder, { recursive: true })
  const archive = `${folder}.tgz`
  try {
    execFileSync('curl', ['-sSfL', '--retry', '4', '-m', '300', '-o', archive, `https://codeload.github.com/${dep.repo}/tar.gz/${dep.commit}`])
    execFileSync('tar', ['xzf', archive, '-C', folder, '--strip-components=1'])
  } catch {
    // Some networks refuse the archive of a repository and still let git read it.
    const clone = `${folder}.git`
    rmSync(clone, { recursive: true, force: true })
    execFileSync('git', ['init', '-q', '--bare', clone])
    execFileSync('git', ['-C', clone, 'fetch', '-q', '--depth', '1', `https://github.com/${dep.repo}`, dep.commit])
    execFileSync('git', ['-C', clone, 'archive', '-o', archive, '--format=tar.gz', '--prefix=source/', dep.commit])
    execFileSync('tar', ['xzf', archive, '-C', folder, '--strip-components=1'])
    rmSync(clone, { recursive: true, force: true })
  }
  rmSync(archive, { force: true })
}

function fetchArchive (dep, folder) {
  const archive = `${folder}.zip`
  const unpacked = `${folder}.unpacked`
  rmSync(unpacked, { recursive: true, force: true })
  mkdirSync(unpacked, { recursive: true })
  execFileSync('curl', ['-sSfL', '--retry', '4', '-m', '300', '-o', archive, dep.url])
  const sha256 = createHash('sha256').update(readFileSync(archive)).digest('hex')
  if (sha256 !== dep.sha256) {
    rmSync(archive)
    throw new Error(`${dep.url} has the SHA-256 ${sha256}, and deps.json says ${dep.sha256}`)
  }
  // CMake, which the build needs anyway, reads zip archives.
  execFileSync('cmake', ['-E', 'tar', 'xf', archive], { cwd: unpacked })
  const [inner, ...more] = readdirSync(unpacked)
  if (inner === undefined || more.length > 0) throw new Error(`${dep.url} is not one folder`)
  renameSync(join(unpacked, inner), folder)
  rmSync(unpacked, { recursive: true })
  rmSync(archive)
}
