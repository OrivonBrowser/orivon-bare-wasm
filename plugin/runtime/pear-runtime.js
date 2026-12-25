// `pear-runtime` for a page: the one member a Pear desktop app uses to start its worker, `PearRuntime.run`, which is a
// `Sidecar` as the package's `lib/run/default.js` makes it. The package's own `index.js` requires `corestore`, `hyperswarm`
// and `rocksdb-native` at its top, so none of it is taken.

export function pearRuntimeFor (Sidecar) {
  return class PearRuntime {
    /** Starts `entrypoint` as a Bare worker; `stdio` is `'pipe'` unless `opts` says otherwise. */
    static run (entrypoint, args = [], opts = {}) {
      return new Sidecar(entrypoint, args, { stdio: 'pipe', ...opts })
    }

    /** Always throws: an instance would be the package's updater, its Corestore and its Hyperswarm, which the page has none of. */
    constructor () {
      throw Object.assign(new Error('orivon-bare-wasm: new PearRuntime() is not available: its updater, its Corestore and its Hyperswarm belong in the worker, which runs as a Bare worker of its own, and Orivon updates apps itself. Start the worker with PearRuntime.run(entrypoint, args).'), { code: 'ERR_ORIVON_NOT_APPLICABLE' })
    }

    run (entrypoint, args = [], opts = {}) {
      return PearRuntime.run(entrypoint, args, opts)
    }
  }
}
