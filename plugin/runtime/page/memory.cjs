// The memory of an add-on that runs on the page's own thread (page/uv/napi.c), and what of the page's is put in it. An add-on reads and writes its own
// memory alone, and the page's buffers are elsewhere, so each is copied in before a call and out after it: nothing of the page's is a view of that
// memory, which would end when it grows.

class Memory {
  /** @param {{ memory: () => Uint8Array, allocate: (size: number) => number, release: (address: number) => void }} native */
  constructor (native) {
    this.native = native
    this.bytes = new Uint8Array(0)
    this.words = null
    /** Frees what belongs to an object of the page's that is gone. */
    this.gone = new FinalizationRegistry((block) => { this.release(block) })
  }

  /** All of it, by address. A view of a memory that has grown since is empty, and is made again. */
  get all () {
    if (this.bytes.length === 0) {
      this.bytes = new Uint8Array(this.native.memory().buffer)
      this.words = new DataView(this.bytes.buffer)
    }
    return this.bytes
  }

  /** The same, for numbers. */
  get view () {
    return this.all === this.bytes ? this.words : null
  }

  /** Room for `size` bytes, at a multiple of 64. */
  block (size) {
    const address = this.native.allocate(Math.max(size, 1))
    if (address === 0) throw new RangeError(`no memory for ${size} bytes`)
    return { address, size }
  }

  release (block) {
    if (block.address !== 0) this.native.release(block.address)
    block.address = 0
  }

  /** What the add-on is handed for the first `length` bytes of `block`: it takes an address from a view of its own memory, and copies any other. */
  at (block, length = block.size) {
    return new Uint8Array(this.all.buffer, block.address, length)
  }
}

module.exports = { Memory }
