// @ts-check
// The module that stands where a package has none: it loads, and throws where something of it is used, naming the package and why. Code that only loads
// it, as a program that asks first where it runs, goes on; a value it computes with a constant of it does not, as nothing here answers in its place.

/** Any member of any member of it is there, and calling, constructing or computing with one throws. Its text is put in the modules, so it names nothing outside itself. */
function refused (what, why, code) {
  const refuse = () => { throw Object.assign(new Error(`${what}: ${why}`), { code }) }
  return new Proxy(function () {}, {
    get (target, member) {
      if (member === Symbol.toPrimitive) return refuse
      // What a promise, a bundler or `extends` asks of any value.
      if (typeof member === 'symbol' || member === 'then' || member === '__esModule' || member in target) return target[member]
      return refused(`${what}.${member}`, why, code)
    },
    apply: refuse,
    construct: refuse
  })
}

/** The code of a part that a page or a WASIX program has no use for, as orivon-shim's own refusals have it. */
const NOT_APPLICABLE = 'ERR_ORIVON_NOT_APPLICABLE'

/**
 * The text of a CommonJS module that refuses. `names` are the ones an ES module imports from it, which its text has to define. With `atOnce` it throws as
 * it is loaded: what asks for it has a way behind it.
 * @param {{ what: string, why: string, names?: string[], atOnce?: boolean }} given
 */
export function refusedText ({ what, why, names = [], atOnce = false }) {
  const [named, because, code] = [what, why, NOT_APPLICABLE].map((one) => JSON.stringify(one))
  if (atOnce) return `throw Object.assign(new Error(${JSON.stringify(`${what}: ${why}`)}), { code: ${code} })\n`
  return `${refused.toString()}\nmodule.exports = refused(${named}, ${because}, ${code})\n${names.map((name) => `module.exports.${name} = refused(${JSON.stringify(`${what}.${name}`)}, ${because}, ${code})\n`).join('')}`
}
