// Rejections are reported in the order they were made, without those that were handled meanwhile, and it takes no longer for each when there are many.
const seen = []
Bare.on('unhandledRejection', (reason) => { seen.push(reason) })
const some = [1, 2, 3, 4].map((n) => Promise.reject(n))
some[3].catch(() => {}) // the last
const more = [5, 6].map((n) => Promise.reject(n))
some[0].catch(() => {}) // the first
some[2].catch(() => {})
more[1].catch(() => {})
more[0].catch(() => {})
Promise.reject(7)
setTimeout(() => {
  console.log(seen.splice(0).join())
  const start = Date.now()
  for (let i = 0; i < 100000; i++) Promise.reject(i)
  setTimeout(() => {
    console.log(seen.length, seen.every((n, i) => n === i), Date.now() - start < 8000 ? 'in time' : 'slow')
  }, 20) // at 1, it may be due before the turn that rejects has ended
})
