// What bytecode could lose: names, text, lines, the owner of an import(), and each kind of constant.
const constants = [1.5, -0, 1e300, 12345678901234567890n, 'caf\u00e9 \u{1f30d}', /a(?<n>b)+/giu, `t${1}`, NaN, 2 ** 31]
class Shape { #hidden = 1; static size = 2; get area () { return this.#hidden + Shape.size } async * each () { yield * [1, 2] } }

function thrower (a, b = 2, ...rest) {
  const inner = () => { throw new RangeError('from line 6') }
  inner()
}

module.exports = function run () {
  let stack
  try { thrower() } catch (err) { stack = err.stack }
  import('./anything')
  return [stack.split('\n').slice(0, 4).join('\n'), thrower.toString(), thrower.length, thrower.name, Shape.toString(), new Shape().area, constants.map(String).join()].join('\n')
}
