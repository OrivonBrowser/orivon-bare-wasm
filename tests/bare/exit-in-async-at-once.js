Bare.on('exit', (code) => console.log('exit', code))
async function main () { Bare.exit(6) }
main().catch(() => { console.log('never: rejected'); Bare.exit(1) })
console.log('never: the next statement')
