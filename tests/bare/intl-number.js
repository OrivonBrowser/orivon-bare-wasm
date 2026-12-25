// Intl.NumberFormat, Intl.PluralRules and Number.prototype.toLocaleString.
const locales = [undefined, 'en', 'it', 'de', 'ja', 'ar', 'tr', 'sv', 'zh', 'ar-EG', 'hi-IN-u-nu-deva', 'de-CH', 'pl']
const values = [0, -0, 1, -1.5, 1234.567, 1e21, 123456789.987654321, 0.000001234, NaN, Infinity, -Infinity, 12345678901234567890n, '12345678901234567890.123456789', '-0', ' 12 ', '0x10', 'x', '', null, undefined, true, [7], { valueOf: () => 5 }, { toString: () => '6.5' }]
const options = [
  undefined, {}, { style: 'percent' }, { style: 'currency', currency: 'EUR' }, { style: 'currency', currency: 'jpy', currencyDisplay: 'name' },
  { style: 'currency', currency: 'USD', currencyDisplay: 'narrowSymbol', currencySign: 'accounting' }, { style: 'currency', currency: 'CHF', currencyDisplay: 'code', minimumFractionDigits: 0 },
  { style: 'unit', unit: 'kilometer-per-hour' }, { style: 'unit', unit: 'megabyte', unitDisplay: 'long' }, { style: 'unit', unit: 'celsius', unitDisplay: 'narrow' },
  { notation: 'scientific' }, { notation: 'engineering' }, { notation: 'compact' }, { notation: 'compact', compactDisplay: 'long' }, { minimumIntegerDigits: 5, useGrouping: false },
  { minimumFractionDigits: 2, maximumFractionDigits: 4 }, { maximumSignificantDigits: 3 }, { minimumSignificantDigits: 4, maximumSignificantDigits: 6, roundingPriority: 'morePrecision', maximumFractionDigits: 1 },
  { useGrouping: 'min2' }, { useGrouping: 'always' }, { useGrouping: true }, { useGrouping: 'false' }, { signDisplay: 'always' }, { signDisplay: 'exceptZero' }, { signDisplay: 'negative' },
  { roundingMode: 'floor', maximumFractionDigits: 0 }, { roundingIncrement: 5, maximumFractionDigits: 2, minimumFractionDigits: 2 }, { trailingZeroDisplay: 'stripIfInteger', minimumFractionDigits: 2 }, { numberingSystem: 'arab' }
]
const attempt = (what, f) => {
  try {
    console.log(what, f())
  } catch (err) {
    console.log(what, err.name, err.message)
  }
}
for (const locale of locales) {
  for (const option of options) {
    const format = new Intl.NumberFormat(locale, option)
    console.log(String(locale), JSON.stringify(option), values.map(format.format).join(' | '))
    console.log(JSON.stringify(format.resolvedOptions()))
    console.log(JSON.stringify(format.formatToParts(-1234.5)), format.formatRange(3, 5.25), '|', format.formatRange('1', 1n), JSON.stringify(format.formatRangeToParts(1, 2)))
    console.log((-98765.4321).toLocaleString(locale, option), 98765432109876543210n.toLocaleString(locale, option))
  }
  for (const option of [undefined, { type: 'ordinal' }, { minimumFractionDigits: 1 }]) {
    const rules = new Intl.PluralRules(locale, option)
    console.log(String(locale), JSON.stringify(option), [0, 1, 2, 3, 4, 5, 11, 12, 21, 22, 100, 101, 1.5, -1, '3', NaN, Infinity, 1e6].map((n) => rules.select(n)).join(' '), rules.selectRange(1, 2), rules.selectRange(0, 1))
    // The categories stand in an order that is the engine's own.
    const { pluralCategories, ...rest } = rules.resolvedOptions()
    console.log(JSON.stringify(rest), pluralCategories.sort().join())
  }
}
const format = new Intl.NumberFormat('en')
console.log(format.format === format.format, format.format.length, JSON.stringify(format.format.name), format.format(), format.formatToParts()[0].value, format.format(1n), format.format(Object(2n)))
for (const [what, option] of Object.entries({
  style: { style: 'x' }, currency: { style: 'currency' }, code: { style: 'currency', currency: 'EURO' }, unit: { style: 'unit' }, 'no such unit': { style: 'unit', unit: 'parsec' }, digits: { minimumFractionDigits: 101 },
  order: { minimumFractionDigits: 5, maximumFractionDigits: 2 }, integer: { minimumIntegerDigits: 0 }, text: { maximumSignificantDigits: 'x' }, bigint: { maximumSignificantDigits: 1n }, increment: { roundingIncrement: 3 },
  incrementOrder: { roundingIncrement: 5 }, grouping: { useGrouping: 'x' }, system: { numberingSystem: '' }, notation: { notation: 'X' }, rounding: { roundingMode: 'up' }, nan: { minimumIntegerDigits: NaN }, big: { minimumIntegerDigits: Infinity }
})) {
  attempt(what, () => new Intl.NumberFormat('en', option).format(1))
  // The words of these are the host's, which cannot know that a method of Number asked.
  if (!['unit', 'no such unit', 'grouping'].includes(what)) attempt(what, () => (1).toLocaleString('en', option))
}
attempt('text digits', () => (1.5).toLocaleString('en', { minimumFractionDigits: '3' }))
attempt('object digits', () => (1.5).toLocaleString('en', { minimumFractionDigits: { valueOf: () => 3 } }))
attempt('range', () => format.formatRange(1))
attempt('range', () => format.formatRange(undefined, 1))
attempt('range', () => format.formatRange(NaN, 1))
attempt('range', () => format.formatRangeToParts(1, NaN))
attempt('symbol', () => format.format(Symbol('s')))
attempt('plural', () => new Intl.PluralRules('en').select(1n))
attempt('plural', () => new Intl.PluralRules('en').selectRange(1))
attempt('plural', () => new Intl.PluralRules('en').selectRange(NaN, 1))
attempt('plural', () => Intl.PluralRules('en'))
attempt('plural', () => new Intl.PluralRules('en', { type: 'x' }))
attempt('tag', () => (1).toLocaleString('x_y'))
attempt('tag', () => (1).toLocaleString(null))
attempt('null', () => (1).toLocaleString('en', null))

console.log([1234.5, 'x', null, undefined, [2345.5, 1n], new Date(NaN)].toLocaleString('de'), new Float64Array([1234.5, 0.25]).toLocaleString('de', { minimumFractionDigits: 1 }), [].toLocaleString(), (1e6).toLocaleString())
const old = Object.create(Intl.NumberFormat.prototype)
console.log(Intl.NumberFormat.call(old, 'de') === old, old.format(1234.5), old.resolvedOptions().locale, Reflect.ownKeys(old).map(String).join(), Intl.NumberFormat('it').format(1.5))
attempt('old', () => Intl.NumberFormat.prototype.formatToParts.call(old, 1))
class Mine extends Intl.NumberFormat { twice (n) { return this.format(2 * n) } }
console.log(new Mine('de').twice(1000.25), Object.prototype.toString.call(new Mine()))
