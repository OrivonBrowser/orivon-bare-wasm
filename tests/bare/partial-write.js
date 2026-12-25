// A write that has no room for a whole character stops before it.
for (const [text, length] of [['\u{1F600}', 3], ['a\u{1F600}', 4], ['ÿ', 1], ['ab€', 4], ['ab€', 5]]) {
  const buffer = Buffer.alloc(8, 0xaa)
  console.log(buffer.write(text, 0, length), [...buffer])
}
