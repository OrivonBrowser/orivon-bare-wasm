// `bare-sidecar`'s `Sidecar` for a page: a Node `Duplex` over a child that runs the site's `bare.wasm`, its IPC connection the
// child's descriptor 3. The members and events are `bare-sidecar` 1.0.1's, `_process` and `_ipc` included, which apps read.
// A start that cannot be made is how Node reports a program that cannot start: the instance, then 'error', then 'close'.
import { spawn } from 'child_process'
import { EventEmitter } from 'events'
import path from 'path'
import { Duplex, PassThrough, Writable } from 'stream'
import { fileURLToPath } from 'url'
import { startOf } from './start.js'

const posix = path.posix ?? path

const notBuilt = (name) => `this site has no Bare worker to start: "orivon-sdk build" writes it with the ${name} plugin`
const noneFound = (name) => `this site was built with no Bare worker: name the worker's file in "plugins": { "${name}": { "entries": ["path/to/worker.js"] } } of orivon.json and build again`

/** The error Node gives a program that cannot start, with the reason after Node's words. */
function startError (file, spawnargs, detail, orivonCode) {
  return Object.assign(new Error(`spawn ${file} ENOENT: ${detail}`), { code: 'ENOENT', errno: -2, syscall: `spawn ${file}`, path: file, spawnargs, orivonCode })
}

/** The children that never started: what is written to one fails, as their start did. */
const refused = new WeakSet()

/** A child that never started, with the streams the modes ask for. */
function refusedChild (error, modes) {
  const child = new EventEmitter()
  const stream = (mode) => {
    if (mode !== 'pipe') return null
    const made = new PassThrough()
    made.end()
    return made
  }
  const ipc = new Duplex({ read () {}, write (chunk, encoding, done) { done(error) } })
  Object.assign(child, { exitCode: error.errno, signalCode: null, kill: () => false, stdin: stream(modes[0]), stdout: stream(modes[1]), stderr: stream(modes[2]) })
  child.stdio = [child.stdin, child.stdout, child.stderr, ipc]
  refused.add(child)
  queueMicrotask(() => {
    child.emit('error', error)
    child.emit('close', error.errno, null)
  })
  return child
}

/** A process that closes its end of the IPC connection, as one does while leaving, fails what was on the way; its exit accounts for it. */
const closedByProcess = (error) => error?.code === 'EPIPE' || error?.code === 'ECONNRESET'

/** A write that is dropped: its callback, the first function among `args`, hears of no error. */
function drop (args) {
  const done = args.find((arg) => typeof arg === 'function')
  if (done !== undefined) queueMicrotask(done)
}

/** The child of the worker the app names `entry`: a path below the app's source folder, or relative to it. `modes` are its streams, and `options` what else the app gives `spawn`. */
export function startWorker (data, entry, args, modes, options = {}) {
  const spawnargs = [entry, ...args.map(String)]
  const name = data?.name ?? 'orivon-bare-wasm'
  if (data === null) return refusedChild(startError('bare', spawnargs, notBuilt(name), 'unavailable'), modes)
  if (Object.keys(data.workers).length === 0) return refusedChild(startError('bare', spawnargs, noneFound(name), 'unavailable'), modes)
  const root = data.cwd.replace(/\/+$/, '')
  const full = posix.resolve(root, entry)
  if (!full.startsWith(`${root}/`)) return refusedChild(startError(entry, spawnargs, `${entry} is no file of the app's source tree`, 'invalid'), modes)
  const wanted = full.slice(root.length + 1)
  if (!Object.hasOwn(data.workers, wanted)) {
    return refusedChild(startError('bare', spawnargs, `${wanted} is not one of the workers this site has: name it in "plugins": { "${name}": { "entries": [...] } } of orivon.json and build again`, 'invalid'), modes)
  }
  const worker = startOf(data, wanted)
  return spawn(worker.command, [...worker.args, ...args], {
    ...options,
    argv0: worker.argv0,
    cwd: options.cwd ?? worker.cwd,
    env: { ...options.env, ...worker.env },
    stdio: modes,
    inPage: { sha256: worker.sha256, files: worker.files }
  })
}

/** The class `Sidecar` of a site whose workers are `data`, or `null` before any build has written them. */
export function sidecarFor (data) {
  return class Sidecar extends Duplex {
    /** `bare`: the version of the runtime the workers run in. */
    static versions = Object.freeze(data?.bare === undefined ? {} : { bare: data.bare })

    /** The worker's side of the IPC connection has ended: what is written from then on is dropped. */
    #peerEnded = false

    constructor (entry, args = [], opts = {}) {
      if (!Array.isArray(args)) {
        opts = args ?? {}
        args = []
      }
      if (typeof entry !== 'string' || entry.startsWith('file:')) entry = fileURLToPath(entry)
      const stdio = typeof opts.stdio === 'string' ? [opts.stdio, opts.stdio, opts.stdio] : (opts.stdio ?? [])
      const modes = [0, 1, 2].map((at) => stdio[at] || 'inherit')
      const child = startWorker(data, entry, args, [...modes, 'pipe'])

      super()

      this._process = child
        .on('exit', (code, signal) => { this.emit('exit', code, signal) })
        .on('close', () => { this.#onclose() })
        .on('error', (error) => { this.#onerror(error) })
      this._ipc = child.stdio[3]
        .on('data', (chunk) => { if (!this.push(chunk)) this._ipc.pause() })
        .on('end', () => {
          this.#peerEnded = true
          this.push(null)
          this.end()
        })
        .on('error', (error) => { this.#onerror(error) })
    }

    get stdin () { return this._process.stdin }
    get stdout () { return this._process.stdout }
    get stderr () { return this._process.stderr }

    kill (signal) { return this._process.kill(signal) }

    write (...args) {
      if (!this.#peerEnded) return super.write(...args)
      drop(args)
      return true
    }

    end (...args) {
      // Not yet ended: this is the connection's own `end()`, as the worker's side ends.
      if (!this.#peerEnded || !this.writableEnded) return super.end(...args)
      drop(args)
      return this
    }

    _read () { this._ipc.resume() }

    _write (chunk, encoding, done) {
      // The connection's own `_write`, past its write machinery: a write that fails there would destroy it, and with it what
      // the worker wrote and the app has not read yet.
      this._ipc._write(chunk, encoding, (error) => {
        // Writes to a connection already destroyed fail too, which the process closing it or the error that destroyed it accounts for.
        done(!refused.has(this._process) && (closedByProcess(error) || this._ipc.destroyed) ? null : error)
      })
    }

    _final (done) {
      this._ipc.end()
      done(null)
    }

    _destroy (error, done) {
      const { exitCode, signalCode } = this._process
      if (exitCode !== null || signalCode !== null) return done(error)
      this._process.once('exit', () => done(error))
      // The process exits on its own once the IPC connection has closed.
      if (!this.readableEnded || !this.writableFinished) this.kill()
    }

    #onclose () {
      if (this.readableEnded) return this.destroy()
      // What is unread from the process drains first.
      this.once('end', () => this.destroy())
      this.push(null)
    }

    #onerror (error) {
      if (!closedByProcess(error)) this.destroy(error)
    }
  }
}
