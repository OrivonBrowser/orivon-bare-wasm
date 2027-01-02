// `child_process.spawn` for an app that runs a worker with the `bare` command: the site's own program with the worker's bundle, the streams as the app asks for
// them. Every other command, and `bare` with no file to run, goes on to the `spawn` behind.
import { startWorker } from './sidecar.js'

/** The options of `bare` itself end at the file it runs. */
const fileOf = (args) => args.findIndex((arg) => !String(arg).startsWith('-'))

export function spawnFor (data, spawn) {
  return function (command, args, options) {
    const at = command === 'bare' && Array.isArray(args) ? fileOf(args) : -1
    if (at === -1) return spawn(command, args, options)
    const { stdio = 'pipe', ...rest } = options ?? {}
    return startWorker(data, String(args[at]), args.slice(at + 1), typeof stdio === 'string' ? [stdio, stdio, stdio] : stdio, rest)
  }
}
