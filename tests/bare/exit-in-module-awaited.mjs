Bare.on('exit', (code) => console.log('exit', code))
await null
Promise.resolve().then(() => console.log('never: a job that waits'))
try { Bare.exit(7) } catch { console.log('never: catch') } finally { console.log('never: finally') }
