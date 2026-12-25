// An async generator is both an async function and a generator function.
async function * each () {}
console.log(each, async function * () {})
console.log(Object.prototype.toString.call(each()), each())
console.log(async () => {}, function * () {})
