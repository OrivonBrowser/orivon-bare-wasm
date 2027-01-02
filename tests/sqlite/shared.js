// A database file that two programs and three threads write to at once, in two ways SQLite keeps its journal, and then one whose writer is killed in a transaction.
const { DatabaseSync } = require('bare-sqlite')
const { spawn } = require('bare-subprocess')
const Thread = require('bare-thread')
const fs = require('bare-fs')
const os = require('bare-os')
const path = require('bare-path')

const folder = path.join(os.tmpdir(), 'orivon-sqlite')
const writer = path.join(path.dirname(__filename), 'writer.js')
const one = (db, sql) => db.prepare(sql).all()[0]
const program = (...args) => spawn(os.execPath(), [writer, ...args], { stdio: ['ignore', 'pipe', 'inherit'] })
const ended = (child) => new Promise((resolve) => child.on('exit', resolve))

async function main () {
  fs.rmSync(folder, { recursive: true, force: true })
  fs.mkdirSync(folder, { recursive: true })
  for (const mode of ['delete', 'truncate']) {
    const file = path.join(folder, `${mode}.db`)
    const db = new DatabaseSync(file, { timeout: 20000 })
    const { journal_mode: got } = one(db, `PRAGMA journal_mode = ${mode}`)
    db.exec('CREATE TABLE entries (id TEXT, i INTEGER, text TEXT); CREATE TABLE total (value INTEGER); INSERT INTO total VALUES (0)')

    const programs = ['program 1', 'program 2'].map((id) => program(file, id, '40'))
    for (const child of programs) child.stdout.resume()
    const exits = Promise.all(programs.map(ended))
    const threads = ['thread 1', 'thread 2', 'thread 3'].map((id) => new Thread(writer, { data: [file, id, 40] }))
    for (const thread of threads) thread.join()
    const { rows, writers } = one(db, 'SELECT count(*) AS rows, count(DISTINCT id) AS writers FROM entries')
    await exits
    const after = one(db, 'SELECT count(*) AS rows, count(DISTINCT id) AS writers FROM entries')
    console.log(got, 'exits', ...(await exits), 'rows', after.rows, 'of', after.writers, 'total', one(db, 'SELECT value FROM total').value, one(db, 'PRAGMA integrity_check').integrity_check, rows >= 120, writers >= 3)

    const victim = program(file, 'lost', '2000')
    await new Promise((resolve) => victim.stdout.once('data', resolve))
    victim.kill('SIGKILL')
    await ended(victim)
    const next = new DatabaseSync(file, { timeout: 2000 })
    console.log('after a kill', one(next, "SELECT count(*) AS n FROM entries WHERE id = 'lost'").n, one(next, 'PRAGMA integrity_check').integrity_check)
    next.exec("INSERT INTO entries VALUES ('after', 0, '')")
    next.close()
    db.close()
    // The host removes a lock folder a moment after the last close.
    await new Promise((resolve) => setTimeout(resolve, 500))
    console.log('left', fs.readdirSync(folder).filter((name) => name.startsWith(mode)).sort().join(' '))
  }
  fs.rmSync(folder, { recursive: true, force: true })
}
main()
