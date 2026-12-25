// Adds rows to a database that others write to: started as a program of its own, or as a thread.
const { DatabaseSync } = require('bare-sqlite')

const [file, id, rows] = Bare.Thread.isMainThread ? Bare.argv.slice(2) : Bare.Thread.self.data
const db = new DatabaseSync(file, { timeout: 20000 })
// Not get() anywhere: it leaves the statement, and with it the transaction, open.
const total = db.prepare('SELECT value FROM total')
const insert = db.prepare('INSERT INTO entries VALUES (?, ?, ?)')
if (id === 'lost') {
  db.exec('PRAGMA cache_size = 2; BEGIN IMMEDIATE')
  for (let i = 0; i < rows; i++) insert.run(id, i, 'y'.repeat(500))
  console.log('in a transaction')
  setInterval(() => {}, 1000)
} else {
  for (let i = 0; i < rows; i++) {
    db.exec('BEGIN IMMEDIATE')
    // Read here and written back below: without a lock that holds, some of it is lost.
    const [{ value }] = total.all()
    insert.run(id, i, 'x'.repeat(500))
    db.prepare('UPDATE total SET value = ?').run(value + 1)
    db.exec('COMMIT')
  }
  db.close()
}
