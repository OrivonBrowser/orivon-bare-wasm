const start = Date.now()
setTimeout(() => console.log('5'), 240)
setTimeout((a, b) => console.log('4', a, b), 120, 'a', 'b')
setImmediate(() => console.log('3'))
queueMicrotask(() => console.log('2'))
console.log('1')
clearTimeout(setTimeout(() => console.log('never'), 5))
let ticks = 0
const interval = setInterval(() => {
  if (++ticks < 3) return
  clearInterval(interval)
  const took = Date.now() - start
  console.log('6', took >= 55 && took < 5000)
}, 20)
const quiet = setInterval(() => {}, 1000)
quiet.unref()
