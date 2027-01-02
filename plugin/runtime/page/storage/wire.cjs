// The messages between a page's stand-ins for the storage add-ons and the program that holds the real ones (page/storage/helper.js). A message
// is 4 bytes of length and one value: null, undefined, a boolean, a number, a string, bytes, an array, a plain object or an Error. Bytes come out as
// an ArrayBuffer of their own, which is what the add-ons hand a caller. Both ends run this file.
'use strict'

const NULL = 0
const UNDEFINED = 1
const FALSE = 2
const TRUE = 3
const INT = 4
const DOUBLE = 5
const STRING = 6
const BYTES = 7
const ARRAY = 8
const OBJECT = 9
const ERROR = 10
const BIGINT = 11

const ERROR_FIELDS = ['name', 'message', 'code', 'errno']

const encoder = new TextEncoder()
const decoder = new TextDecoder()

class Writer {
  constructor () {
    this.bytes = new Uint8Array(1024)
    this.view = new DataView(this.bytes.buffer)
    this.at = 4
  }

  room (more) {
    if (this.at + more <= this.bytes.length) return
    let size = this.bytes.length * 2
    while (size < this.at + more) size *= 2
    const grown = new Uint8Array(size)
    grown.set(this.bytes.subarray(0, this.at))
    this.bytes = grown
    this.view = new DataView(grown.buffer)
  }

  tag (tag) {
    this.room(1)
    this.bytes[this.at++] = tag
  }

  size (value) {
    this.room(4)
    this.view.setUint32(this.at, value, true)
    this.at += 4
  }

  text (value) {
    this.room(4 + value.length * 3)
    const { written } = encoder.encodeInto(value, this.bytes.subarray(this.at + 4))
    this.view.setUint32(this.at, written, true)
    this.at += 4 + written
  }

  value (value) {
    if (value === null) return this.tag(NULL)
    if (value === undefined) return this.tag(UNDEFINED)
    switch (typeof value) {
      case 'boolean': return this.tag(value ? TRUE : FALSE)
      case 'number':
        if (Number.isInteger(value) && value >= -0x80000000 && value <= 0x7fffffff && !Object.is(value, -0)) {
          this.tag(INT)
          this.room(4)
          this.view.setInt32(this.at, value, true)
          this.at += 4
        } else {
          this.tag(DOUBLE)
          this.room(8)
          this.view.setFloat64(this.at, value, true)
          this.at += 8
        }
        return
      case 'bigint':
        this.tag(BIGINT)
        return this.text(String(value))
      case 'string':
        this.tag(STRING)
        return this.text(value)
    }
    if (ArrayBuffer.isView(value)) return this.blob(new Uint8Array(value.buffer, value.byteOffset, value.byteLength))
    if (value instanceof ArrayBuffer) return this.blob(new Uint8Array(value))
    if (Array.isArray(value)) {
      this.tag(ARRAY)
      this.size(value.length)
      for (let i = 0; i < value.length; i++) this.value(value[i])
      return
    }
    if (value instanceof Error) {
      this.tag(ERROR)
      const fields = ERROR_FIELDS.filter((key) => value[key] !== undefined)
      this.size(fields.length)
      for (const key of fields) {
        this.text(key)
        this.value(value[key])
      }
      return
    }
    this.tag(OBJECT)
    const keys = Object.keys(value)
    this.size(keys.length)
    for (const key of keys) {
      this.text(key)
      this.value(value[key])
    }
  }

  blob (bytes) {
    this.tag(BYTES)
    this.size(bytes.length)
    this.room(bytes.length)
    this.bytes.set(bytes, this.at)
    this.at += bytes.length
  }
}

/** One message as the bytes that are written. */
function encode (value) {
  const writer = new Writer()
  writer.value(value)
  writer.view.setUint32(0, writer.at - 4, true)
  return writer.bytes.subarray(0, writer.at)
}

function decodeOne (bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength)
  let at = 0
  const size = () => {
    const value = view.getUint32(at, true)
    at += 4
    return value
  }
  const text = () => {
    const length = size()
    at += length
    return decoder.decode(bytes.subarray(at - length, at))
  }
  const value = () => {
    const tag = bytes[at++]
    switch (tag) {
      case NULL: return null
      case UNDEFINED: return undefined
      case FALSE: return false
      case TRUE: return true
      case INT: at += 4; return view.getInt32(at - 4, true)
      case DOUBLE: at += 8; return view.getFloat64(at - 8, true)
      case BIGINT: return BigInt(text())
      case STRING: return text()
      case BYTES: {
        const length = size()
        at += length
        // A copy with a memory of its own: a Buffer's own `slice` is a view.
        return new Uint8Array(bytes.subarray(at - length, at)).buffer
      }
      case ARRAY: {
        const length = size()
        const array = new Array(length)
        for (let i = 0; i < length; i++) array[i] = value()
        return array
      }
      default: {
        const object = tag === ERROR ? new Error() : {}
        for (let i = size(); i > 0; i--) {
          const key = text()
          object[key] = value()
        }
        return object
      }
    }
  }
  return value()
}

/** Takes the bytes of a stream as they come and calls `on` with each whole message. */
function decoderOf (on) {
  let held = []
  let length = 0
  let wanted = 4
  return (chunk) => {
    held.push(chunk)
    length += chunk.length
    if (length < wanted) return
    let all = held[0]
    if (held.length > 1) {
      all = new Uint8Array(length)
      let at = 0
      for (const part of held) {
        all.set(part, at)
        at += part.length
      }
    }
    let at = 0
    wanted = 4
    while (all.length - at >= 4) {
      const size = (all[at] | all[at + 1] << 8 | all[at + 2] << 16 | all[at + 3] << 24) >>> 0
      if (all.length - at < 4 + size) {
        wanted = 4 + size
        break
      }
      const message = decodeOne(all.subarray(at + 4, at + 4 + size))
      at += 4 + size
      on(message)
    }
    length = all.length - at
    held = length === 0 ? [] : [new Uint8Array(all.subarray(at))]
  }
}

module.exports = { encode, decoderOf }
