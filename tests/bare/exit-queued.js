// Bare.exit() outside a promise job: the jobs queued before it still run, and then the exit handlers.
Bare.on('exit', (code) => {
  console.log('exit', code)
  Promise.resolve().then(() => console.log('a job of the exit handler'))
})
Promise.resolve().then(() => console.log('a job queued before'))
queueMicrotask(() => console.log('a microtask queued before'))
Bare.exit(3)
