// runs: timer job
// A rejection nobody handled is heard of when Bare.exit() follows it, in a promise job too.
Bare.on('exit', (code) => console.log('exit', code))
function end () {
  Promise.reject(new Error('nobody waits'))
  Bare.exit(5)
}
if (Bare.argv[2] === 'job') queueMicrotask(end)
else setTimeout(end, 1)
