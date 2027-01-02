// A program that runs under Bare, started in the page: the site's `bare.wasm` over the program's bundle, as a `bare` command
// run from the project's folder, a server's with pipes and one of the terminal with a terminal. It is fetched with every file
// it is handed before it runs, so only the small files of `server.files` or `terminal.files` are handed to it; the large ones
// are written into the site's own files while it runs, and kept there for the next start.
import { spawn } from 'child_process'
import { promises as fs } from 'fs'
import path from 'path'
import { workerEnv } from './start.js'

const posix = path.posix ?? path

/** What is kept of the program's output until somebody listens. */
const MOST_KEPT = 500

const hex = async (bytes) => [...new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))].map((byte) => byte.toString(16).padStart(2, '0')).join('')

/** Writes `files` into the site's files, after removing what an earlier version of the site left of one, and remembers them. */
async function placing (cwd, files, say) {
  const marker = `${cwd}/.orivon/bare-files.json`
  const placed = await fs.readFile(marker, 'utf8').then((text) => JSON.parse(text)).catch(() => ({}))
  const wanted = []
  for (const file of files) {
    if (placed[file.path] === file.sha256 && await fs.stat(file.path).then(() => true, () => false)) continue
    // Gone until the new one is there, rather than read as the old one.
    await fs.rm(file.path, { force: true }).catch(() => {})
    delete placed[file.path]
    wanted.push(file)
  }
  /** The writes of the marker, one after another. */
  let saved = Promise.resolve()
  return async () => {
    await Promise.all(wanted.map(async (file) => {
      try {
        const answer = await fetch(file.url)
        if (!answer.ok) throw new Error(`the site answered ${String(answer.status)}`)
        const bytes = new Uint8Array(await answer.arrayBuffer())
        if (await hex(bytes) !== file.sha256) throw new Error('its SHA-256 differs from the one the site was built with')
        await fs.mkdir(posix.dirname(file.path), { recursive: true })
        await fs.writeFile(`${file.path}.part`, bytes)
        await fs.rename(`${file.path}.part`, file.path)
        placed[file.path] = file.sha256
        saved = saved.then(async () => {
          await fs.mkdir(posix.dirname(marker), { recursive: true })
          await fs.writeFile(marker, JSON.stringify(placed))
        })
        await saved
      } catch (error) {
        say('stderr', `${file.path} could not be written into the site's files: ${error.message}\n`)
      }
    }))
  }
}

/** What the program is handed before it runs: each bundle where its entry stands, so that what is read beside one is what was packed there, and the small files. */
export function handedAhead (data, files) {
  const later = new Set(data.later ?? [])
  const bundles = Object.entries(data.workers).map(([entry, held]) => ({ path: `${data.cwd}/${entry}.bundle`, url: held.url, sha256: held.sha256 }))
  return [...bundles, ...files.filter((file) => !later.has(file.path))]
}

/**
 * `start` of a `server` or `terminal` project, from the data of its build (`null` before any build has written it). With `terminal`,
 * the size of one, the program has it as its terminal: what it shows is its `stdout`, `write` is what the person types, `resize`
 * tells it of a new size, `pause` and `resume` hold what it prints, and `stop` takes the signal.
 */
export function serverFor (data) {
  return function start ({ run, args = [], env = {}, files = [], terminal }) {
    const listeners = { output: [], exit: [] }
    const kept = []
    let ended
    let child
    let stopped = false
    let size = terminal
    let paused = false
    /** What was typed before there was a program to take it. */
    let typed = ''

    const say = (stream, text) => {
      if (listeners.output.length > 0) for (const heard of listeners.output) heard(stream, text)
      else if (kept.push([stream, text]) > MOST_KEPT) kept.shift()
    }
    const end = (code, signal, reason) => {
      if (ended !== undefined) return
      ended = [code, signal, reason]
      for (const heard of listeners.exit) heard(...ended)
    }

    async function launch () {
      const name = data?.name ?? 'orivon-bare-wasm'
      if (data === null) return end(null, null, `this site has no program to start: "orivon-sdk build" writes it with the ${name} plugin`)
      const entry = posix.normalize(run)
      const bundle = data.workers[entry]
      if (bundle === undefined) return end(null, null, `this site was built without ${run}: build it again`)

      const later = new Set(data.later ?? [])
      const rest = files.filter((file) => later.has(file.path))
      // A site that cannot keep files still starts the program, which finds the large ones missing and says why.
      const place = rest.length === 0 ? undefined : await placing(data.cwd, rest, say).catch((error) => { say('stderr', `the large files of the program cannot be written: ${error.message}\n`) })
      if (stopped) return end(null, 'SIGTERM')

      child = spawn(data.program.url, [`${data.cwd}/${entry}.bundle`, ...args.map(String)], {
        argv0: 'bare',
        cwd: data.cwd,
        env: { ...workerEnv(data.cwd), ...env },
        stdio: ['pipe', 'pipe', 'pipe'],
        ...(size === undefined ? {} : { terminal: size }),
        inPage: { sha256: data.program.sha256, files: handedAhead(data, files) }
      })
      let failure
      let exited = false
      child.stdin?.on('error', () => {})
      for (const stream of ['stdout', 'stderr']) {
        child[stream]?.setEncoding('utf8')
        child[stream]?.on('data', (text) => say(stream, text))
      }
      if (paused) child.stdout?.pause()
      if (typed !== '') child.stdin?.write(typed)
      const given = size
      // A size that changed while the program was being fetched: it hears of none before it runs.
      child.on('spawn', () => { if (size !== given) child.resize?.(size.columns, size.rows) })
      child.on('error', (error) => { failure = error.message })
      child.on('exit', () => { exited = true })
      child.on('close', (code, signal) => { if (exited) end(code, signal); else end(null, null, failure) })
      await place?.()
    }

    queueMicrotask(() => { launch().catch((error) => end(null, null, error.message)) })

    return {
      onOutput (heard) {
        listeners.output.push(heard)
        for (const [stream, text] of kept.splice(0)) heard(stream, text)
      },
      onExit (heard) {
        listeners.exit.push(heard)
        if (ended !== undefined) queueMicrotask(() => heard(...ended))
      },
      stop (signal) {
        stopped = true
        child?.kill(signal)
      },
      ...(terminal === undefined ? {} : {
        write (text) { if (child === undefined) typed += text; else child.stdin?.write(text) },
        resize (columns, rows) {
          size = { columns, rows }
          child?.resize?.(columns, rows)
        },
        pause () { paused = true; child?.stdout?.pause() },
        resume () { paused = false; child?.stdout?.resume() }
      })
    }
  }
}
