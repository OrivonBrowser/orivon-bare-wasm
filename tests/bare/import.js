// import() from a script: what it gives, when, and to whom it belongs.
const later = require('./fixtures/imports/later')
async function main () {
  console.log('before')
  const first = import('./fixtures/imports/one.mjs')
  console.log(first instanceof Promise, 'after')
  const one = await first
  console.log(one.default, one.name, Object.keys(one), Object.prototype.toString.call(one))
  console.log(await import('./fixtures/imports/one.mjs') === one)
  console.log((await import('./fixtures/imports/script.js')).default)
  console.log((await import('./fixtures/imports/data.json', { with: { type: 'json' } })).default)
  // From a function of another file, called here: relative to that file.
  console.log((await later('./one.mjs')).name)
  // From text that this file, and that file, made into code.
  console.log((await new Function('return import("./fixtures/imports/one.mjs")')()).name)
  console.log((await (0, eval)('import("./fixtures/imports/one.mjs")')).name)
  console.log((await eval('(() => import("./fixtures/imports/one.mjs"))()')).name)
  console.log((await later.text('./one.mjs')).name)
  for (const name of ['./fixtures/imports/nowhere.mjs', './fixtures/imports/throws.mjs', './fixtures/imports/broken.mjs', './fixtures/imports/one.mjs']) {
    const options = name.endsWith('one.mjs') ? { with: { type: 'json' } } : undefined
    await import(name, options).then(() => console.log('never', name), (err) => console.log(name, err.name, err.code))
  }
  await import({ toString () { throw new RangeError('a specifier that throws') } }).catch((err) => console.log(err.message))
  await import('./fixtures/imports/one.mjs', 1).catch((err) => console.log(err.name))
  const order = []
  await Promise.all([
    import('./fixtures/imports/two.mjs').then(() => order.push('two')),
    import('./fixtures/imports/one.mjs').then(() => order.push('one'))
  ])
  console.log(order.sort().join())
  setTimeout(async () => console.log('from a timer', (await import('./fixtures/imports/two.mjs')).default), 1)
}
main()
