// @ts-check
// Old major versions of linked add-ons that a worker can have all the same. An add-on's JavaScript and the binding in `bare.wasm` fit at one version
// (`linked.js`), and what another major's package answers an app may differ, so a major is here by name only after that version's own tests passed in
// `bare.wasm` (`tests/old-majors.sh`, which runs them again for a new program). Every other one throws by name where it is used.

import { fileURLToPath } from 'node:url'

/**
 * `linked`: the majors whose tests pass over the linked version's JavaScript, which the worker then gets. `own`: for the last version of a major whose tests
 * do not, the linked version whose binding its own JavaScript calls word for word as that one's does, and over which its tests pass. `adapted`: the majors
 * whose names a module of `majors/` answers over the linked version's JavaScript, refusing by name what that has nothing for.
 * @type {Record<string, { linked?: number[], own?: Record<string, string>, adapted?: Record<string, string> }>}
 */
export const MAJORS = {
  'bare-fs': { linked: [2, 3] },
  'bare-module': { adapted: { 5: 'bare-module-6.cjs', 6: 'bare-module-6.cjs' } },
  'bare-os': { linked: [2] },
  'bare-performance': { linked: [1] },
  'bare-pipe': { linked: [3] },
  'bare-signals': { own: { '3.0.2': '5.0.1', '4.2.0': '5.0.1' } },
  'bare-subprocess': { own: { '5.2.3': '6.2.4' } },
  'bare-tls': { own: { '3.2.1': '4.2.2' } },
  'bare-tty': { linked: [4] },
  'sodium-native': { linked: [4] }
}

const majorOf = (version) => version.split('.')[0]
export const sameMajor = (a, b) => majorOf(a) === majorOf(b)

/** Whether the linked version of `name` answers the apps of `version`'s major, its own or an older one. */
export const answersFor = (name, version, linked) => sameMajor(version, linked) || MAJORS[name]?.linked?.includes(Number(majorOf(version))) === true || adapterFor(name, version, linked) !== undefined

/** The module that gives `name` the names of `version`'s major over the linked version, or undefined. */
export function adapterFor (name, version, linked) {
  const file = sameMajor(version, linked) ? undefined : MAJORS[name]?.adapted?.[majorOf(version)]
  return file === undefined ? undefined : fileURLToPath(new URL(`./majors/${file}`, import.meta.url))
}

/** The linked version whose binding the JavaScript of `name` at `version` runs over as it is, where `held`, the versions the program holds, has it. */
export const ownOver = (name, version, held) => { const linked = MAJORS[name]?.own?.[version]; return linked !== undefined && held.includes(linked) ? linked : undefined }

/** The versions of `name` other than `held` that an app may install: the last of a major that keeps its own JavaScript. */
export const ownVersions = (name, held) => Object.keys(MAJORS[name]?.own ?? {}).filter((version) => ownOver(name, version, held) !== undefined)
