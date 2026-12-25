// Each module has an import.meta of its own, made at its first use, however it was reached.
import { url, dirname, filename, own, later, again } from './fixtures/meta/inner.mjs'
import { seen } from './fixtures/meta/circle-a.mjs'
import * as unused from './fixtures/meta/lazy.mjs'

const short = (value) => String(value).replace(/^.*\/(?=(fixtures|import-meta))/, '')
console.log('main', short(import.meta.url), import.meta.main, short(import.meta.filename), Object.keys(import.meta).join())
console.log(['resolve', 'asset', 'addon', 'cache'].map((name) => typeof import.meta[name]).join(), typeof import.meta.addon.resolve, import.meta.addon.host === Bare.Addon.host)
console.log('inner', short(url), short(dirname), short(filename), own, short(later()), again())
console.log('resolves from', short(import.meta.resolve('./fixtures/meta/lazy.mjs')))
console.log('circle', seen.map(short).join())
console.log('one object', import.meta === import.meta, Object.getPrototypeOf(import.meta))
import.meta.mine = 1
console.log('kept', import.meta.mine, later.meta().mine)

console.log('first used now', short(unused.where()))
console.log('import()', short((await import('./fixtures/meta/imported.mjs')).default))
console.log('through a script', short((await import('./fixtures/meta/requires.js')).default))
class Holder { static url = import.meta.url; get () { return import.meta.url } }
console.log(short(Holder.url), short(new Holder().get()))
setTimeout(() => console.log('later', short(later())), 1)
