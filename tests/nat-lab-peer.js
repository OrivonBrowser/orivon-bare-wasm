// One side of nat-lab.sh: <writer|reader> <bootstrap> <topic> [trace]. The writer announces the topic, the reader finds it; each
// sends a line. With `trace` it also says what hyperdht's hole punching does: the firewalls it found, the sockets it opened and the
// datagrams it sent, with times.
/* global Bare */
const b4a = require('b4a')
const Hyperswarm = require('hyperswarm')
const crypto = require('hypercore-crypto')
const [role, bootstrap, topic, trace] = Bare.argv.slice(2)

let asked = Date.now()
const say = (...words) => console.log(...words, `@${Date.now() - asked}`)

function tracePunch () {
  const Holepuncher = require('hyperdht/lib/holepuncher')
  const sent = { low: 0, normal: 0 }
  let watched = false
  function watch (socket) {
    if (watched) return
    watched = true
    const proto = Object.getPrototypeOf(socket)
    const send = proto.send
    proto.send = function (buffer, port, host, ttl) {
      if (buffer.byteLength === 1) sent[ttl === 5 ? 'low' : 'normal']++
      return send.apply(this, arguments)
    }
  }
  function wrap (name, before, after) {
    const real = Holepuncher.prototype[name]
    Holepuncher.prototype[name] = function (...args) {
      watch(this.socket)
      before.call(this, ...args)
      const result = real.apply(this, args)
      if (after && result && result.then) result.then(() => after.call(this))
      return result
    }
  }
  wrap('punch', function () { say('punch: ours', this.nat.firewall, 'theirs', this.remoteFirewall, 'addresses', this.remoteAddresses.length) })
  wrap('_openBirthdaySockets', function () { say('birthday: opening') }, function () { say('birthday: opened', this._allHolders.length, 'low-ttl sent', sent.low, 'still punching', this.punching) })
  wrap('_keepAliveRandomNat', function () { say('keepalive over', this._allHolders.length, 'sockets') })
  wrap('_randomProbes', function () { say('random probes start') })
  wrap('_onholepunchmessage', function () { if (!this.gotOne) { this.gotOne = true; say('first punch message in, sent so far', sent.low + sent.normal) } })
  wrap('destroy', function () { if (!this.destroyed) say('puncher gone, connected', this.connected, 'sockets', this._allHolders.length, 'sent low', sent.low, 'normal', sent.normal) })
  setInterval(() => { if (sent.low + sent.normal) say('sent low', sent.low, 'normal', sent.normal) }, 2000).unref()
}

if (trace === 'trace') tracePunch()
const swarm = new Hyperswarm({ bootstrap: bootstrap.split(',') })
swarm.on('connection', (socket) => {
  say('connected', `${socket.rawStream.remoteHost}:${socket.rawStream.remotePort}`)
  socket.on('error', () => {})
  socket.on('data', (data) => say('got', b4a.toString(data)))
  socket.write(b4a.from(`a line from the ${role}`))
})

async function main () {
  asked = Date.now()
  say('joining')
  await swarm.join(crypto.hash(b4a.from(topic)), { server: role === 'writer', client: role === 'reader' }).flushed()
  say('joined')
}
main().catch((error) => { console.error(error.stack || error); Bare.exit(1) })
