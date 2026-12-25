// `corestore` and `hyperswarm` for code of the page, in the versions that stand on a native add-on. A Pear desktop app's main
// process requires both at its top and makes one of each only for the package's updater, which Orivon does itself, so
// requiring them must not end the page: making one says where it belongs.

const belongs = (name, addon) => Object.assign(new Error(`orivon-bare-wasm: new ${name}() is not available in a page: it stands on the native add-on ${addon}. It belongs in the app's Bare worker, where the add-on is there. Start the worker with PearRuntime.run(entrypoint, args) and keep it there.`), { code: 'ERR_ORIVON_NOT_APPLICABLE' })

export class Corestore {
  constructor () { throw belongs('Corestore', 'rocksdb-native') }
}

export class Hyperswarm {
  constructor () { throw belongs('Hyperswarm', 'udx-native') }
}
