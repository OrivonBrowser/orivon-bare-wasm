// A surrogate that has no partner is U+FFFD in UTF-8.
const text = 'a\ud800b\udc00\ud83d\ude00\ud7ff'
console.log([...Buffer.from(text)], Buffer.byteLength(text))

// Bytes that are not UTF-8 are U+FFFD in a string.
const bytes = [0xff, 0x2d, 0xed, 0xa0, 0x80, 0x2d, 0xc0, 0xaf, 0x2d, 0xf4, 0x90, 0x80, 0x80, 0x2d, 0xe2, 0x82, 0x2d, 0xc3]
console.log([...Buffer.from(Buffer.from(bytes).toString())])
console.log(['d', 'g'].map((name) => new URLSearchParams('d=%ed%a0%80&g=%f4%90%80%80').get(name).length))
