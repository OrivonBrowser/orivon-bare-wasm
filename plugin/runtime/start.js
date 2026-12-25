// What a worker is started with, said once: the program the page starts before the app asks (`early`) and the one `Sidecar`
// spawns are the same start only if every value is equal.

/** The folders of the app's files as the host has them. */
const HOME = '/orivon/app'

export const workerEnv = (cwd) => ({ HOME, TMPDIR: `${HOME}/tmp`, PWD: cwd })

/** The start of the worker `entry` of `data`, the app's own arguments to follow `args`. */
export function startOf (data, entry) {
  const worker = data.workers[entry]
  // The bundle stands where the entry does, so that what the worker reads beside itself is what the app packed there.
  const bundle = `${data.cwd}/${entry}.bundle`
  return {
    command: data.program.url,
    argv0: 'bare',
    args: [bundle],
    env: workerEnv(data.cwd),
    cwd: data.cwd,
    pipes: [3],
    sha256: data.program.sha256,
    files: [{ path: bundle, url: worker.url, sha256: worker.sha256 }]
  }
}
