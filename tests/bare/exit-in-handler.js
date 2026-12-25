// runs: uncaughtException unhandledRejection beforeExit
Bare.on('exit', (code) => console.log('exit', code))
Bare.on(Bare.argv[2], (what) => {
  console.log(Bare.argv[2], what && what.message)
  queueMicrotask(() => console.log('a microtask of the handler'))
  Bare.exit(16)
})
if (Bare.argv[2] === 'unhandledRejection') { Promise.reject(new Error('one')); Promise.reject(new Error('two')) }
if (Bare.argv[2] === 'uncaughtException') setTimeout(() => { throw new Error('thrown') }, 1)
