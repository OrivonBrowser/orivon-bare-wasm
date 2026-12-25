// Data as deep as a program may meet, and as deep as none does.
const nested = (n) => '['.repeat(n) + ']'.repeat(n)
console.log(JSON.stringify(JSON.parse(nested(700))) === nested(700))
for (const n of [100000]) {
  try { console.log(JSON.stringify(JSON.parse(nested(n))) === nested(n)) } catch (err) { console.log(err.name, err.message) }
}
