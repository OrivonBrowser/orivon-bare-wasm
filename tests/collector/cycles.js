// Objects that refer to each other and that nobody else has are freed without anybody asking, and a FinalizationRegistry and a WeakRef say so.
let finalized = 0
const registry = globalThis.registry = new FinalizationRegistry(() => { finalized++ })
const refs = []

function drop (n, watched) {
  for (let i = 0; i < n; i++) {
    const a = { i }
    const b = { a }
    a.b = b
    if (i >= watched) continue
    registry.register(a, i)
    refs.push(new WeakRef(a))
  }
}

drop(200000, 2000)
let turns = 0
setTimeout(function turn () {
  drop(50000, 0)
  if (++turns < 5) return setTimeout(turn, 1)
  const alive = refs.filter((ref) => ref.deref() !== undefined).length
  console.log(finalized === 2000 ? 'ok' : 'WRONG', `${finalized} of 2000 finalized`)
  console.log(alive === 0 ? 'ok' : 'WRONG', `${alive} of 2000 still there`)
}, 1)
