console.log('in the thread', Bare.Thread.isMainThread)
new Int32Array(Bare.Thread.self.data)[0] = 42
