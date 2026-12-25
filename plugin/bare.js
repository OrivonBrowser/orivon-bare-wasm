// @ts-check
// What says a file of the project is Bare's: the global `Bare`, a `bare:` module, or a module that works only there. A `bare-*`
// package that is plain JavaScript (`bare-rpc`, `bare-events`) says nothing: Electron code loads it too.

/** The modules that need the runtime: each has a native part, or stands on one that has. */
const RUNTIME_MODULES = new Set([
  'abort', 'assert', 'atomics', 'buffer', 'channel', 'console', 'crypto', 'dgram', 'dns', 'encoding', 'env', 'fetch', 'fs', 'hrtime',
  'http', 'http1', 'https', 'inspect', 'inspector', 'ipc', 'module', 'net', 'os', 'path', 'performance', 'pipe', 'process', 'readline',
  'realm', 'repl', 'signals', 'stdio', 'structured-clone', 'subprocess', 'tcp', 'thread', 'timers', 'tls', 'tty', 'type', 'url', 'util',
  'vm', 'worker', 'ws', 'zlib'
].map((name) => `bare-${name}`))

/** Modules that make a bundle or a build of an app: who loads one is a build script. */
const PACKERS = /^bare-(pack|bundle|build|make|link|dev|unpack)($|[/-])/

/** The members of `Bare` that only a program of its own has a use for. */
const PROGRAM_MEMBERS = new Set(['IPC', 'argv', 'on', 'once', 'addListener', 'prependListener', 'exit', 'exitCode'])

const GLOBAL = String.raw`(?<![.\w$])(?:(?:globalThis|global)\s*\??\.\s*)?Bare(?![\w$])`
const MEMBER = new RegExp(String.raw`${GLOBAL}\s*\??\.\s*([\w$]+)`, 'g')
const INDEXED = new RegExp(String.raw`${GLOBAL}\s*(?:\?\.)?\s*\[`)
const DESTRUCTURED = new RegExp(String.raw`\{([^{}]*)\}\s*=\s*${GLOBAL}(?!\s*[.?\[])`, 'g')
const ALIASED = new RegExp(String.raw`(?<![=!<>])=\s*${GLOBAL}(?!\s*[.?\[(:])`)

/** The package of a specifier that names no scheme and no path: `bare-fs/promises` is `bare-fs`. */
const packageOf = (specifier) => specifier.split('/')[0]

/**
 * `bare`: the file is written for Bare. `program`: it uses Bare as a program does. `packer`: it loads what packs an app.
 * @param {string} code the masked code (`code.js`)
 * @param {readonly string[]} specifiers what the file loads
 */
export function usesOfBare (code, specifiers) {
  const members = [...code.matchAll(MEMBER)].map((match) => match[1])
  const taken = [...code.matchAll(DESTRUCTURED)].flatMap((match) => match[1].split(',').map((one) => one.split(/[:=]/)[0].trim()))
  const runtime = specifiers.some((specifier) => specifier.startsWith('bare:') || RUNTIME_MODULES.has(packageOf(specifier)))
  return {
    bare: runtime || members.length > 0 || taken.length > 0 || INDEXED.test(code) || ALIASED.test(code),
    program: runtime || [...members, ...taken].some((name) => PROGRAM_MEMBERS.has(name)),
    packer: specifiers.some((specifier) => PACKERS.test(specifier))
  }
}
