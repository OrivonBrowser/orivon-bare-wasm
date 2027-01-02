// `pear-run` for a page: `run(link, args)` starts a file of the app as a Bare worker and gives the connection to it, as the package does with the Pear runtime
// of the computer. A program that ends with a code other than 0 is a `crash` on it.

export function pearRunFor (Sidecar) {
  return function run (link, args = []) {
    if (/^pear:/.test(link)) throw Object.assign(new Error(`orivon-bare-wasm: pear-run cannot start ${link}: it is an app on the peer-to-peer network, and a page starts only the workers its site was built with. Start a file of the app.`), { code: 'ERR_ORIVON_NOT_APPLICABLE' })
    const pipe = new Sidecar(link, args)
    return pipe.on('exit', (exitCode) => { if (exitCode !== 0) pipe.emit('crash', { exitCode }) })
  }
}
