const make = require('./fixtures/recursion')
const run = make()
run('main').then(() => new Promise((resolve) => setTimeout(resolve, 1))).then(() => run('in a promise job')).then(() => {
  const thread = new Bare.Thread('/recursion-thread.js', `(${make})()('in a thread')`)
  thread.join()
  console.log('alive')
})
