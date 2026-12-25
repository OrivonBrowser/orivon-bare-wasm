// Two timers of one millisecond run without the jobs of the first between them, in native Bare too: both are set as one begins.
for (const now = Date.now(); Date.now() === now;) continue
console.log('start')
setTimeout(() => {
  console.log('timeout 1')
  Promise.resolve().then(() => console.log('microtask of timeout 1'))
}, 0)
setTimeout(() => console.log('timeout 2'), 0)
Promise.resolve()
  .then(() => console.log('then 1'))
  .then(() => console.log('then 2'))
;(async () => {
  console.log('async')
  await null
  console.log('after await')
  for await (const n of (async function* () {
    yield 1
    yield 2
  })())
    console.log('yielded', n)
})()
console.log('end')
