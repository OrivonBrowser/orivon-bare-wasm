Bare.on('exit', (code) => console.log('exit', code))
import('./fixtures/exits.mjs').then(() => console.log('never: loaded'), () => { console.log('never: rejected'); Bare.exit(1) })
