// runs: Europe/Rome America/New_York Asia/Kolkata Australia/Lord_Howe UTC
// Intl.DateTimeFormat, the locale methods of Date and Date's own local time, in one time zone after another.
const locales = [undefined, 'en', 'it', 'de', 'ja', 'ar', 'tr', 'sv', 'zh', 'en-GB-u-ca-buddhist', 'fa', 'ja-JP-u-ca-japanese-nu-hanidec', 'he-u-ca-hebrew']
const attempt = (what, f) => {
  try {
    console.log(what, f())
  } catch (err) {
    console.log(what, err.name, err.message)
  }
}

// Date alone: what is local, on both sides of each change of the clock, before there were zones, and far away.
const moments = [
  0, 1e12, -1, -1e10, 1711846799999, 1711846800000, 1729990799999, 1729990800000, 1710053999999, 1710054000000, 1730613599999, 1730613600000, 1743260400000, 1761004800000,
  -2.2e12, -4e12, -1e13, -62135596800000, -62167219200000, -8.64e15, 8.64e15, 4e12, 253402300800000
]
for (const at of moments) {
  const date = new Date(at)
  console.log(at, String(date), date.getTimezoneOffset(), date.toDateString(), '|', date.toTimeString(), '|', date.toISOString(), date.getFullYear(), date.getMonth(), date.getDate(), date.getDay(), date.getHours(), date.getMinutes(), date.getSeconds(), date.getMilliseconds())
}
const local = [[2024, 2, 31, 1, 59, 59], [2024, 2, 31, 2, 30], [2024, 2, 31, 3], [2024, 9, 27, 2, 30], [2024, 9, 27, 1, 30], [2024, 2, 10, 2, 30], [2024, 10, 3, 1, 30], [2024, 9, 6, 2, 15], [2024, 3, 7, 1, 45], [1890, 0, 1], [1945, 6, 1], [99, 0, 1], [0, 0], [-1, 0, 1], [2024, 13, -5, 25, 61, 61, 1001], [275760, 8, 13], [275760, 8, 14]]
for (const parts of local) {
  const date = new Date(...parts)
  console.log(parts.join(), date.getTime(), String(date))
}
const moved = new Date(2024, 2, 30, 2, 30)
moved.setDate(31)
console.log(moved.getTime(), moved.setHours(2), moved.setMonth(9), moved.setDate(27), moved.setMinutes(45), moved.setFullYear(50), moved.setYear(99), moved.setHours(NaN))
for (const text of ['2024-07-01', '2024-07-01T12:00', '2024-07-01T12:00:00.5', '2024-07-01T12:00Z', '2024-07-01T12:00+05:30', '1 Jul 2024 12:00', 'Jul 1, 2024', 'Mon Jul 01 2024 12:00:00 GMT+0200 (Central European Summer Time)', String(new Date(1e12))]) console.log(text, Date.parse(text))
console.log(typeof Date(), new Date(2024, 6).valueOf(), Date.UTC(2024, 6), new Date(NaN).getTimezoneOffset(), String(new Date(NaN)))
console.log(new Date(1e12).toString() === `${new Date(1e12).toDateString()} ${new Date(1e12).toTimeString()}`, new Intl.DateTimeFormat().resolvedOptions().timeZone)

const dates = [0, 1e12, 1711846800000, -4e12, 1735689599999]
const options = [
  undefined, {}, { dateStyle: 'full' }, { dateStyle: 'long', timeStyle: 'short' }, { timeStyle: 'full' }, { dateStyle: 'short', timeStyle: 'medium' }, { month: 'long' }, { weekday: 'short', day: '2-digit', month: 'short' },
  { year: '2-digit', month: 'narrow' }, { hour: 'numeric' }, { hour: '2-digit', minute: '2-digit', hour12: true }, { hour: 'numeric', hourCycle: 'h23' }, { hour: 'numeric', hour12: false }, { second: 'numeric', fractionalSecondDigits: 3 },
  { era: 'short' }, { dayPeriod: 'long', hour: 'numeric' }, { timeZoneName: 'long' }, { timeZone: 'Asia/Tokyo', timeZoneName: 'short' }, { timeZone: 'utc', dateStyle: 'medium', timeStyle: 'long' }, { timeZone: '+05:30', hour: 'numeric', timeZoneName: 'longOffset' },
  { calendar: 'islamic-civil', dateStyle: 'long' }, { numberingSystem: 'thai', dateStyle: 'short' }
]
for (const locale of locales) {
  for (const option of options) {
    const format = new Intl.DateTimeFormat(locale, option)
    console.log(String(locale), JSON.stringify(option), dates.map(format.format).join(' | '))
    console.log(JSON.stringify(format.resolvedOptions()))
    console.log(JSON.stringify(format.formatToParts(1e12)))
    console.log(format.formatRange(1e12, 1e12 + 9e7), '|', format.formatRange(new Date(0), 1), JSON.stringify(format.formatRangeToParts(1e12, 1e12 + 1e7)))
    const date = new Date(1e12)
    attempt('both', () => date.toLocaleString(locale, option))
    attempt('date', () => date.toLocaleDateString(locale, option))
    attempt('time', () => date.toLocaleTimeString(locale, option))
  }
}
const format = new Intl.DateTimeFormat('en')
console.log(format.format === format.format, format.format.length, JSON.stringify(format.format.name), format.format(null), format.format('0'), format.format({ valueOf: () => 1e12 }), format.format() === format.format(Date.now()))
for (const [what, option] of Object.entries({ zone: { timeZone: 'Europe/Nowhere' }, empty: { timeZone: '' }, month: { month: 'x' }, style: { dateStyle: 'x' }, both: { dateStyle: 'short', month: 'long' }, digits: { fractionalSecondDigits: 4 }, zero: { fractionalSecondDigits: 0 }, calendar: { calendar: 'x' }, cycle: { hourCycle: 'h25' }, matcher: { formatMatcher: 'x' } })) {
  attempt(what, () => new Intl.DateTimeFormat('en', option).format(0))
  attempt(what, () => new Date(0).toLocaleTimeString('en', option))
}
attempt('date with a time style', () => new Date(0).toLocaleDateString('en', { timeStyle: 'short' }))
attempt('time with a date style', () => new Date(0).toLocaleTimeString('en', { dateStyle: 'short' }))
attempt('NaN', () => format.format(NaN))
attempt('NaN', () => format.formatToParts(NaN))
attempt('too far', () => format.format(8.64e15 + 1))
attempt('range', () => format.formatRange(1))
attempt('range', () => format.formatRange(1, NaN))
attempt('BigInt', () => format.format(1n))
attempt('not a date', () => new Date(NaN).toLocaleString('de') + new Date(NaN).toLocaleDateString() + new Date(NaN).toLocaleTimeString('x_y'))
attempt('null', () => new Date(0).toLocaleString('en', null))
const old = Object.create(Intl.DateTimeFormat.prototype)
console.log(Intl.DateTimeFormat.call(old, 'de') === old, old.format(0), old.resolvedOptions().locale, Intl.DateTimeFormat('it', { month: 'long' }).format(0))
