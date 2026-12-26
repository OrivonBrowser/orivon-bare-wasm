// @ts-check
// Which pack the project lists beside this package: a listed package that is a plugin of the SDK and depends on this one.
import { existsSync, readFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { isFields } from './findings.js'
import { readProjectFile } from './project-file.js'
import { NAME } from './words.js'

const LISTS = ['dependencies', 'devDependencies', 'optionalDependencies']

function manifestAt (file) {
  try {
    const read = JSON.parse(readFileSync(file, 'utf8'))
    return isFields(read) ? read : {}
  } catch {
    return {}
  }
}

/** The package.json of the package `name` as Node finds it from the folder `from`. */
function installed (name, from) {
  for (let dir = from; ; dir = dirname(dir)) {
    const file = join(dir, 'node_modules', name, 'package.json')
    if (existsSync(file)) return manifestAt(file)
    if (dirname(dir) === dir) return {}
  }
}

const isPack = (manifest) => isFields(manifest.orivon) && manifest.orivon.plugin !== undefined &&
  ['dependencies', 'peerDependencies'].some((key) => isFields(manifest[key]) && Object.hasOwn(manifest[key], NAME))

/** The name of the first pack the project at `dir` lists and orivon.json does not leave out, or undefined. */
export function listedPack (dir) {
  const project = manifestAt(join(dir, 'package.json'))
  const plugins = readProjectFile(dir).plugins
  const names = LISTS.flatMap((key) => (isFields(project[key]) ? Object.keys(project[key]) : []))
  return names.sort().find((name) => name !== NAME && !(isFields(plugins) && plugins[name] === false) && isPack(installed(name, dir)))
}
