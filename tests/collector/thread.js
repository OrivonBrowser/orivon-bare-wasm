// A thread has a collector of its own.
const { Thread } = Bare
new Thread('/collects.js', `
  let finalized = 0
  const registry = globalThis.registry = new FinalizationRegistry(() => { finalized++ })
  const drop = (n, watched) => {
    for (let i = 0; i < n; i++) {
      const a = {}
      a.a = a
      if (i < watched) registry.register(a, i)
    }
  }
  drop(100000, 1000)
  let turns = 0
  setTimeout(function turn () {
    drop(50000, 0)
    if (++turns < 5) return setTimeout(turn, 1)
    console.log(finalized === 1000 ? 'ok' : 'WRONG', finalized + ' of 1000 finalized in a thread')
  }, 1)
`).join()
