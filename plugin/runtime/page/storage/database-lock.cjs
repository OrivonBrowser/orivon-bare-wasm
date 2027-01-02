// The lock a database is handed: a descriptor of the page that it owns from then on. It lets the lock go while it is suspended, takes it again as
// it resumes and closes the descriptor when it closes.
'use strict'

function lockOf (files, locks, fd) {
  return {
    release () { return files.close(fd) },
    suspend () { locks.unlock(fd, 0, 0) },
    resume (done) { locks.lock(fd, 0, 0, true).then(() => { done(null) }, done) }
  }
}

module.exports = { lockOf }
