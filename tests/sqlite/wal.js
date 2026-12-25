// A write-ahead log needs memory that every program with the database open shares. There is none, so asking for one leaves the journal as it is, and one connection that
// keeps the database to itself has it, as SQLite does wherever that memory is missing.
const { DatabaseSync } = require('bare-sqlite')
const fs = require('bare-fs')

const file = '/wal.db'
for (const name of [file, `${file}-wal`]) fs.rmSync(name, { force: true })
const all = (db, sql) => JSON.stringify(db.prepare(sql).all().map((row) => Object.values(row)[0]))

let db = new DatabaseSync(file)
console.log('shared', all(db, 'PRAGMA journal_mode = wal'))
db.close()

db = new DatabaseSync(file)
console.log('alone', all(db, 'PRAGMA locking_mode = exclusive'), all(db, 'PRAGMA journal_mode = wal'))
db.exec('CREATE TABLE t (a); INSERT INTO t VALUES (1), (2)')
console.log('beside the file', fs.existsSync(`${file}-wal`))
db.close()

db = new DatabaseSync(file)
console.log('again', all(db, 'PRAGMA locking_mode = exclusive'), all(db, 'SELECT a FROM t'), all(db, 'PRAGMA journal_mode = delete'))
db.close()

db = new DatabaseSync(file)
console.log('without the log', all(db, 'SELECT a FROM t'), all(db, 'PRAGMA integrity_check'))
db.close()
