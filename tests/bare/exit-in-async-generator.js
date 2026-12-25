Bare.on('exit', (code) => console.log('exit', code))
async function * numbers () {
  yield 1
  Promise.resolve().then(() => console.log('never: a job that waits'))
  try {
    Bare.exit(9)
    yield 2
  } catch {
    console.log('never: catch')
  } finally {
    console.log('never: finally')
  }
}
async function main () {
  for await (const n of numbers()) console.log('yielded', n)
  console.log('never: after')
}
main().catch(() => { console.log('never: rejected'); Bare.exit(1) })
