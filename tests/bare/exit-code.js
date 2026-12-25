Bare.exitCode = 259
Bare.on('beforeExit', (code) => console.log('beforeExit', code))
Bare.on('exit', (code) => console.log('exit', code))
