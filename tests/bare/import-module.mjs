// The same from a module, with a top-level await.
console.log('before')
const { name } = await import('./fixtures/imports/one.mjs')
console.log(name)
const one = await import('./fixtures/imports/one.mjs')
import * as again from './fixtures/imports/one.mjs'
console.log(one === again)
console.log((await import('./fixtures/imports/script.js')).default)
console.log((await import('./fixtures/imports/two.mjs')).default)
await import('./fixtures/imports/nowhere.mjs').catch((err) => console.log(err.code))
