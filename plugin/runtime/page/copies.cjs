// Calls into an add-on of the page's own thread with the page's buffers: each is copied to the add-on's memory before the call and back after it, then wiped
// there. Two that overlap are copied as one piece, so what is worked on in place is. A call that is answered later copies back its answer alone: what the app
// did meanwhile with what it had handed over, as wiping a password, stays done.
'use strict'

/** Room for the buffers of one call; a call that needs more gets its own. */
const ROOM = 64 * 1024
/** What libsodium's states ask for. */
const ALIGNED = 64
/** What the widest array of numbers asks for. */
const WIDEST = 8

const aligned = (size) => (size + ALIGNED - 1) & -ALIGNED
const isBuffer = (value) => value instanceof ArrayBuffer || (typeof SharedArrayBuffer === 'function' && value instanceof SharedArrayBuffer)

/** One stretch of the page's memory; one that overlaps another is part of it, its `whole`. */
const whole = (piece) => {
  while (piece.whole !== undefined) piece = piece.whole
  return piece
}

/** Adds what a call was given to `pieces` and answers where it is in them. */
function add (pieces, buffer, offset, length) {
  // From a place an array of wide numbers can start at too.
  const piece = { buffer, from: offset - offset % WIDEST, to: offset + length, whole: undefined, address: 0 }
  for (const other of pieces) {
    if (other.buffer !== buffer || other.from >= piece.to || piece.from >= other.to) continue
    const one = whole(other)
    const mine = whole(piece)
    if (one === mine) continue
    one.from = Math.min(one.from, mine.from)
    one.to = Math.max(one.to, mine.to)
    mine.whole = one
  }
  pieces.push(piece)
  return { piece, offset, length }
}

/** A view as a list holds it: itself, or the `field` of an object. */
const viewIn = (one) => (ArrayBuffer.isView(one) ? one : one.field)

/** @param {import('./memory.cjs').Memory} memory */
function copiesOf (memory) {
  const room = memory.block(ROOM)
  let busy = false

  /**
   * Calls `call` with copies of the buffers in `args`: views, or a buffer with an offset and a length, in a list too, or as the `field` of an object of one.
   * `written` names the places in `args` of what it writes, everything where it is left out. `later`: it goes on after it returned, and answers in those alone.
   */
  return function run (call, args, { written, later = false } = {}) {
    const pieces = []
    const places = args.map((arg, i) => {
      if (ArrayBuffer.isView(arg)) return add(pieces, arg.buffer, arg.byteOffset, arg.byteLength)
      if (isBuffer(arg)) return add(pieces, arg, args[i + 1], args[i + 2])
      if (Array.isArray(arg)) return arg.map(viewIn).map((one) => add(pieces, one.buffer, one.byteOffset, one.byteLength))
      return undefined
    })
    const wholes = pieces.filter((piece) => piece.whole === undefined)
    const size = wholes.reduce((sum, piece) => sum + aligned(piece.to - piece.from), 0)
    const own = later || busy || size > ROOM
    const block = own ? memory.block(size) : room
    if (!own) busy = true

    let at = block.address
    for (const piece of wholes) {
      piece.address = at
      at += aligned(piece.to - piece.from)
      memory.all.set(new Uint8Array(piece.buffer, piece.from, piece.to - piece.from), piece.address)
    }
    const addressOf = ({ piece, offset }) => whole(piece).address + offset - whole(piece).from

    const finish = () => {
      const all = memory.all
      const back = (buffer, from, length, address) => {
        // Detached or made smaller by the page while the call went on.
        if (buffer.byteLength >= from + length) new Uint8Array(buffer, from, length).set(all.subarray(address, address + length))
      }
      if (written === undefined) for (const { buffer, from, to, address } of wholes) back(buffer, from, to - from, address)
      else for (const place of written.map((i) => places[i])) back(place.piece.buffer, place.offset, place.length, addressOf(place))
      all.fill(0, block.address, block.address + size)
      if (own) memory.release(block)
      else busy = false
    }

    // From here on nothing takes memory, so the views hold.
    const { buffer } = memory.all
    // The add-on tells arrays of numbers apart by their kind; any of bytes is one of bytes to it.
    const view = (place, like) => (like.BYTES_PER_ELEMENT > 1 ? new like.constructor(buffer, addressOf(place), like.length) : new Uint8Array(buffer, addressOf(place), place.length))
    const handed = args.map((arg, i) => {
      const place = places[i]
      if (place === undefined) return isBuffer(args[i - 1]) ? addressOf(places[i - 1]) : arg
      if (isBuffer(arg)) return buffer
      return Array.isArray(arg) ? place.map((one, at) => { const like = arg[at]; return ArrayBuffer.isView(like) ? view(one, like) : { ...like, field: view(one, like.field) } }) : view(place, arg)
    })

    if (later) {
      const done = handed.pop()
      handed.push((code) => {
        finish()
        done(code)
      })
      return call(...handed)
    }
    try {
      return call(...handed)
    } finally {
      finish()
    }
  }
}

module.exports = { copiesOf, isBuffer }
