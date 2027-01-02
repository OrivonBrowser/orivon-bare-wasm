// Node's dgram with the one thing a page does otherwise: a bind goes to another process, so the socket has no address until it is listening.
'use strict'
const dgram = require('node:dgram')

const LATER_MS = Number(process.env.LATER_MS ?? 2)

class Socket extends dgram.Socket {
  bind (...args) {
    setTimeout(() => {
      try {
        super.bind(...args)
      } catch (error) {
        // Closed meanwhile.
        if (error.code !== 'ERR_SOCKET_DGRAM_NOT_RUNNING') throw error
      }
    }, LATER_MS)
    return this
  }
}

module.exports = { ...dgram, Socket, createSocket: (...args) => new Socket(...args) }
