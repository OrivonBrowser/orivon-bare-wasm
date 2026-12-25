Bare.on('uncaughtException', (err) => console.log('caught', err.name, err.message))
setTimeout(() => console.log('still running'), 20)
setTimeout(() => {
  throw new RangeError('handled')
}, 1)
