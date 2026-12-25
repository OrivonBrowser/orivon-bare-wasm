// Bare.exit() ends the script where it stands, in an async function too: nothing after it runs and no handler hears of it.
Bare.on('exit', (code) => console.log('exit', code))
async function main () {
  await null
  Promise.resolve().then(() => console.log('never: a job that waits'))
  try {
    Bare.exit(5)
  } catch {
    console.log('never: catch')
  } finally {
    console.log('never: finally')
  }
  console.log('never: after')
}
main().then(() => console.log('never: then'), () => { console.log('never: rejected'); Bare.exit(1) })
