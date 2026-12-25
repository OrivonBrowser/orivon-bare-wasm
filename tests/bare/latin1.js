// A character above U+00FF is written as latin1 by the low byte of each of its UTF-16 code units.
const text = 'é\u0100\u20ac\ud83d\ude00\0z'
for (const encoding of ['latin1', 'ascii', 'binary']) {
  const buffer = Buffer.alloc(8, 0xff)
  console.log(encoding, buffer.write(text, encoding), [...buffer], [...Buffer.from(text, encoding)], Buffer.byteLength(text, encoding))
}
