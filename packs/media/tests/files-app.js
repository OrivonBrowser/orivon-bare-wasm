// files-app.js <files> <out>: decodes, scales and encodes each file of tests/files-make.sh with the add-ons, and prints one line a step: its name, a
// hash of the pixels or bytes that came out, and the time. Run by tests/files.sh in bare.wasm and in native Bare, whose lines are compared.
const fs = require('bare-fs')
const path = require('bare-path')
const crypto = require('bare-crypto')
const jpeg = require('bare-jpeg')
const png = require('bare-png')
const webp = require('bare-webp')
const gif = require('bare-gif')
const tiff = require('bare-tiff')
const heif = require('bare-heif')
const svg = require('bare-svg')
const exif = require('bare-exif')
const resample = require('bare-image-resample')
const ffmpeg = require('bare-ffmpeg')

const files = Bare.argv[2]
const out = Bare.argv[3]
const only = Bare.argv[4]
const read = (name) => fs.readFileSync(path.join(files, name))
const hash = (...parts) => {
  const h = crypto.createHash('sha256')
  for (const part of parts) h.update(part)
  return h.digest('hex').slice(0, 16)
}

function step (name, run) {
  if (only && !name.startsWith(only)) return
  const start = Date.now()
  try {
    const said = run()
    console.log(`${name}\t${said}\t${Date.now() - start}`)
  } catch (error) {
    console.log(`${name}\tERROR ${error.message}\t${Date.now() - start}`)
  }
}

const image = (decoded) => `${decoded.width}x${decoded.height} ${hash(decoded.data)}`
const frames = (decoded) => { const all = [...decoded.frames]; return `${decoded.width}x${decoded.height} ${all.length} frames ${hash(...all.map((frame) => frame.data))}` }

let big
step('jpeg 12MP decode', () => image(big = jpeg.decode(read('big.jpg'))))
let small
step('resample 12MP to 1000x750', () => image(small = resample.resize(big, 1000, 750)))
step('jpeg encode', () => hash(jpeg.encode(small, { quality: 85 })))
step('png encode', () => hash(png.encode(small)))
step('webp encode', () => hash(webp.encode(small, { quality: 80 })))
step('png alpha decode', () => image(png.decode(read('alpha.png'))))
step('webp alpha decode', () => image(webp.decode(read('alpha.webp'))))
step('gif animated decode', () => frames(gif.decodeAnimated(read('anim.gif'))))
step('webp animated decode', () => frames(webp.decodeAnimated(read('anim.webp'))))
step('gif animated encode', () => hash(gif.encodeAnimated(gif.decodeAnimated(read('anim.gif')))))
step('webp animated encode', () => hash(webp.encodeAnimated(webp.decodeAnimated(read('anim.webp')))))
step('tiff multi-page decode', () => image(tiff.decode(read('multi.tiff'))))
step('heic decode', () => image(heif.decode(read('sample.heic'))))
step('heic with exif decode', () => image(heif.decode(read('exif-orientation.heic'))))
step('avif decode', () => image(heif.decode(read('sample.avif'))))
step('svg render', () => image(svg.decode(read('sample.svg'))))
step('exif read', () => { using data = new exif.Data(read('exif.jpg')); return `orientation ${data.entry(exif.constants.tags.ORIENTATION).read()}` })

// Every frame of a video and every sample of its sound, decoded.
function demux (name) {
  const io = new ffmpeg.IOContext(read(name))
  using format = new ffmpeg.InputFormatContext(io)
  using packet = new ffmpeg.Packet()
  using frame = new ffmpeg.Frame()
  const streams = []
  for (const stream of format.streams) {
    const decoder = stream.decoder()
    decoder.open()
    streams[stream.index] = { video: stream.codecParameters.type === ffmpeg.constants.mediaTypes.VIDEO, codec: stream.codec.name, decoder, hash: crypto.createHash('sha256'), frames: 0, pcm: [] }
  }
  const take = (one) => {
    while (one.decoder.receiveFrame(frame)) {
      one.frames++
      if (one.video) {
        const picture = new ffmpeg.Image(frame.format, frame.width, frame.height)
        picture.read(frame)
        one.hash.update(picture.data)
      } else {
        const samples = new ffmpeg.Samples({ noAlignment: true })
        samples.read(frame)
        one.hash.update(samples.data)
        one.pcm.push(Buffer.from(Buffer.from(samples.data)))
      }
    }
  }
  while (format.readFrame(packet)) {
    const one = streams[packet.streamIndex]
    one.decoder.sendPacket(packet)
    packet.unref()
    take(one)
  }
  return streams.map((one) => {
    one.decoder.sendPacket(null)
    take(one)
    one.decoder.destroy()
    if (!one.video) fs.writeFileSync(path.join(out, `${name}.${one.codec}.pcm`), Buffer.concat(one.pcm))
    return `${one.codec} ${one.frames} frames ${one.hash.digest('hex').slice(0, 16)}`
  }).join(', ')
}
step('mp4 h264+aac decode', () => demux('h264aac.mp4'))
step('webm vp9+opus decode', () => demux('vp9opus.webm'))

// Thirty frames of a moving pattern through each video encoder.
function encode (codec, width, height, count, options = {}) {
  using context = new ffmpeg.CodecContext(new ffmpeg.Encoder(codec))
  context.width = width
  context.height = height
  context.pixelFormat = ffmpeg.constants.pixelFormats.YUV420P
  context.timeBase = new ffmpeg.Rational(1, 30)
  context.framerate = new ffmpeg.Rational(30, 1)
  context.bitRate = 400000
  for (const [key, value] of Object.entries(options)) context.setOption(key, value)
  context.open()
  using packet = new ffmpeg.Packet()
  const h = crypto.createHash('sha256')
  let bytes = 0
  const drain = () => {
    while (context.receivePacket(packet)) {
      h.update(packet.data)
      bytes += packet.data.length
      packet.unref()
    }
  }
  for (let i = 0; i < count; i++) {
    using frame = new ffmpeg.Frame()
    frame.width = width
    frame.height = height
    frame.format = ffmpeg.constants.pixelFormats.YUV420P
    frame.pts = i
    frame.alloc()
    const picture = new ffmpeg.Image(frame.format, width, height)
    for (let at = 0; at < picture.data.length; at++) picture.data[at] = (at % width + i * 4 + ((at / width) | 0)) & 255
    picture.fill(frame)
    context.sendFrame(frame)
    drain()
  }
  context.sendFrame(null)
  drain()
  return `${bytes} bytes ${h.digest('hex').slice(0, 16)}`
}
step('vp8 encode 640x360x30', () => encode('libvpx', 640, 360, 30, { 'cpu-used': '4' }))
step('vp9 encode 640x360x30', () => encode('libvpx-vp9', 640, 360, 30, { 'cpu-used': '6', deadline: 'realtime' }))
step('av1 encode 640x360x30', () => encode('libsvtav1', 640, 360, 30, { preset: '10' }))
