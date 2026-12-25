// The same for a script that requires modules, for one with an await in it, and in a thread, which has modules of its own.
const short = (value) => String(value).replace(/^.*\/(?=fixtures)/, '')
console.log(short(require('./fixtures/meta/required.mjs').url))
import('./fixtures/meta/awaited.mjs').then(({ url, nested }) => {
  console.log(short(url), short(nested))
  const thread = new Bare.Thread('/thread.mjs', `
    const meta = () => import.meta
    console.log('in a thread', import.meta.url, import.meta.main, typeof import.meta.resolve, meta() === import.meta)
  `)
  thread.join()
})
