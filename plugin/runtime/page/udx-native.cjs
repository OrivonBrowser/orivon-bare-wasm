// The binding of `udx-native` on the page's own thread: what its `binding.js` answers elsewhere, over the package's own `binding.cc` and libudx as
// WebAssembly (page/build.sh).
//
// The package's JavaScript makes the native structures itself, as buffers, and the native code works in them. Here each of those buffers stands for a
// structure in the add-on's memory, which lives as long as the buffer does. What the JavaScript reads in one without a call is a counter, at an offset
// it asks the binding for each time: asking is when that counter is brought over. Bytes to send are copied when they are written and freed when they
// are acknowledged; bytes that came are copied to the buffer the JavaScript would have been given them in.
'use strict'

const { connect } = require('./host.cjs')

/** Room kept with a request for its next bytes; more than this is given back when the bytes have left. */
const KEPT = 64 * 1024

/**
 * @param {any} addon the add-on, loaded
 * @param {object} [given] `connect`'s
 */
function bindingOf (addon, given) {
  /** The structure a buffer of the package's stands for. */
  const structures = new WeakMap()
  /** Those whose counters still change, by kind. */
  const live = { udx: new Set(), socket: new Set(), stream: new Set() }
  /** The package's socket by the number the page has for it, and the one that binds now. */
  const bound = new Map()
  let binds
  const moved = (id, port) => {
    const socket = bound.get(id)?.deref()
    // The port of a socket is a field its JavaScript keeps.
    if (socket !== undefined) socket._port = port
  }
  const lost = (id, error) => {
    const socket = bound.get(id)?.deref()
    // udx-native's sockets have no such event, so nobody has to listen for it: the console has said it.
    if (socket !== undefined && socket.listenerCount('error') > 0) socket.emit('error', error)
  }
  const { memory } = connect(addon, { ...given, moved, lost, bound: (id) => { bound.set(id, new WeakRef(binds)) } })

  const make = (buffer, more) => {
    const block = memory.block(buffer.byteLength)
    memory.all.set(buffer, block.address)
    memory.gone.register(buffer, block)
    const structure = { block, buffer: new WeakRef(buffer), ...more }
    structures.set(buffer, structure)
    return structure
  }

  const view = (structure) => memory.at(structure.block)
  /** What a call is handed for a buffer that holds a structure. */
  const of = (buffer) => view(structures.get(buffer))

  /** Brings the 8 bytes around `offset` of every structure of `kind` to the buffer that stands for it. */
  const bring = (kind, offset) => {
    const at = offset & ~7
    for (const structure of live[kind]) {
      const buffer = structure.buffer.deref()
      if (buffer === undefined) live[kind].delete(structure)
      else buffer.set(memory.all.subarray(structure.block.address + at, structure.block.address + Math.min(at + 8, buffer.byteLength)), at)
    }
  }

  const ended = (kind, structure) => {
    live[kind].delete(structure)
    structure.buffer.deref()?.set(view(structure))
  }

  // Bytes that came. The native code fills `room`, in its own memory, and says how many bytes to take from it; `target` is the buffer the package's
  // JavaScript takes them from.

  const receiver = (target) => {
    const room = memory.block(target.byteLength)
    return { room, target }
  }
  const take = (into, length) => { into.target.set(memory.all.subarray(into.room.address, into.room.address + length)) }
  const next = (into, target) => {
    into.target = target
    return memory.at(into.room, Math.min(into.room.size, target.byteLength))
  }

  // Bytes to send. Making room may move the memory, which ends the views of it: room first, views after.

  const give = (request, parts, length) => {
    if (request.data === undefined || request.data.size < length) {
      if (request.data !== undefined) memory.release(request.data)
      else memory.gone.register(request.owner, request.data = { address: 0, size: 0 })
      Object.assign(request.data, memory.block(length))
    }
    let at = request.data.address
    for (const part of parts) {
      memory.all.set(part, at)
      at += part.byteLength
    }
    return memory.at(request.data, length)
  }
  const sent = (request) => {
    if (request?.data !== undefined && request.data.size > KEPT) {
      memory.release(request.data)
      request.data.size = 0
    }
  }
  const requestOf = (buffer) => {
    const known = structures.get(buffer)
    if (known !== undefined) return known
    const request = make(buffer)
    // Not the buffer itself, which this is kept alive by.
    request.owner = request
    return request
  }

  const binding = {
    udx_napi_init (handle, buffer) {
      const udx = make(handle)
      udx.messages = receiver(buffer)
      memory.gone.register(handle, udx.messages.room)
      live.udx.add(udx)
      addon.udx_napi_init(view(udx), memory.at(udx.messages.room))
    },

    udx_napi_socket_init (udx, handle, context, onsend, onmessage, onclose, reallocMessage) {
      const { messages } = structures.get(udx)
      const socket = make(handle, { context: new WeakRef(context), sends: [] })
      live.socket.add(socket)
      addon.udx_napi_socket_init(of(udx), view(socket), context,
        function (id, status) {
          sent(socket.sends[id])
          onsend.call(this, id, status)
        },
        function (length, port, host, family) {
          take(messages, length)
          return next(messages, onmessage.call(this, length, port, host, family))
        },
        function () {
          ended('socket', socket)
          onclose.call(this)
        },
        function () { return next(messages, reallocMessage.call(this)) })
    },

    udx_napi_socket_bind (handle, port, host, family, flags) {
      binds = structures.get(handle).context.deref()
      try {
        return addon.udx_napi_socket_bind(of(handle), port, host, family, flags)
      } finally {
        binds = undefined
      }
    },

    udx_napi_socket_send_ttl (handle, request, id, buffer, port, host, family, ttl) {
      const socket = structures.get(handle)
      const own = socket.sends[id] = requestOf(request)
      const bytes = give(own, [buffer], buffer.byteLength)
      addon.udx_napi_socket_send_ttl(view(socket), view(own), id, bytes, port, host, family, ttl)
    },

    udx_napi_stream_init (udx, handle, id, framed, context, ondata, onend, ondrain, onack, onsend, onmessage, onclose, onfirewall, onremotechanged, reallocData, reallocMessage) {
      const { messages } = structures.get(udx)
      const stream = make(handle, { writes: [], sends: [], data: undefined })
      live.stream.add(stream)
      addon.udx_napi_stream_init(of(udx), view(stream), id, framed, context,
        function (length) {
          take(stream.data, length)
          return next(stream.data, ondata.call(this, length))
        },
        function (length) {
          if (length > 0) take(stream.data, length)
          onend.call(this, length)
        },
        ondrain,
        function (id) {
          sent(stream.writes[id])
          onack.call(this, id)
        },
        function (id, status) {
          sent(stream.sends[id])
          onsend.call(this, id, status)
        },
        function (length) {
          take(messages, length)
          return next(messages, onmessage.call(this, length))
        },
        function (error) {
          ended('stream', stream)
          onclose.call(this, error)
        },
        onfirewall,
        onremotechanged,
        function () { return next(stream.data, reallocData.call(this)) },
        function () { return next(messages, reallocMessage.call(this)) })
    },

    udx_napi_stream_recv_start (handle, buffer) {
      const stream = structures.get(handle)
      stream.data = receiver(buffer)
      memory.gone.register(handle, stream.data.room)
      addon.udx_napi_stream_recv_start(view(stream), memory.at(stream.data.room))
    },

    udx_napi_stream_write (handle, request, id, buffer) {
      const stream = structures.get(handle)
      const own = stream.writes[id] = requestOf(request)
      const bytes = give(own, [buffer], buffer.byteLength)
      return addon.udx_napi_stream_write(view(stream), view(own), id, bytes)
    },

    // The parts are copied to one place, so they are one part to the native code.
    udx_napi_stream_writev (handle, request, id, buffers) {
      const stream = structures.get(handle)
      const own = stream.writes[id] = requestOf(request)
      const bytes = give(own, buffers, buffers.reduce((sum, part) => sum + part.byteLength, 0))
      return addon.udx_napi_stream_write(view(stream), view(own), id, bytes)
    },

    udx_napi_stream_write_end (handle, request, id, buffer) {
      const stream = structures.get(handle)
      const own = stream.writes[id] = requestOf(request)
      const bytes = give(own, [buffer], buffer.byteLength)
      return addon.udx_napi_stream_write_end(view(stream), view(own), id, bytes)
    },

    udx_napi_stream_send (handle, request, id, buffer) {
      const stream = structures.get(handle)
      const own = stream.sends[id] = requestOf(request)
      const bytes = give(own, [buffer], buffer.byteLength)
      return addon.udx_napi_stream_send(view(stream), view(own), id, bytes)
    },

    udx_napi_lookup (udx, request, host, family, context, onlookup) {
      const own = make(request)
      addon.udx_napi_lookup(of(udx), view(own), host, family, context, onlookup)
    },

    udx_napi_interface_event_init (udx, handle, context, onevent, onclose) {
      const own = make(handle)
      addon.udx_napi_interface_event_init(of(udx), view(own), context, onevent, onclose)
    }
  }

  // The rest take one or two structures and plain values.
  for (const [name, value] of Object.entries(addon)) {
    if (name === 'page' || Object.hasOwn(binding, name)) continue
    if (typeof value === 'function') {
      binding[name] = (...args) => value(...args.map((arg) => structures.has(arg) ? of(arg) : arg))
      continue
    }
    const [, kind] = /^offsetof_udx_(?:(socket|stream)_)?t_/.exec(name) ?? []
    if (!name.startsWith('offsetof_udx_')) binding[name] = value
    else Object.defineProperty(binding, name, { enumerable: true, get: () => { bring(kind ?? 'udx', value); return value } })
  }
  return binding
}

module.exports = { bindingOf }
