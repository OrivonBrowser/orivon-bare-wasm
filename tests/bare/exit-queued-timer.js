Bare.on('exit', (code) => console.log('exit', code))
setTimeout(() => {
  Promise.resolve().then(() => console.log('a job of the timer'))
  Bare.exit(4)
}, 1)
setTimeout(() => console.log('never: the next timer'), 1)
