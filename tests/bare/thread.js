const shared = new SharedArrayBuffer(4)
const thread = new Bare.Thread(
  '/in-memory.js',
  `console.log('in the thread', Bare.Thread.isMainThread); new Int32Array(Bare.Thread.self.data)[0] = 42`,
  { data: shared }
)
thread.join()
console.log('from the thread', new Int32Array(shared)[0], Bare.Thread.isMainThread)
