// Intl.RelativeTimeFormat, ListFormat, DisplayNames, Segmenter, DurationFormat and Locale, and the functions of Intl itself.
const locales = [undefined, 'en', 'it', 'de', 'ja', 'ar', 'tr', 'sv', 'zh', 'pl', 'th']
const attempt = (what, f) => {
  try {
    console.log(what, f())
  } catch (err) {
    console.log(what, err.name, err.message)
  }
}
const show = (value) => JSON.stringify(value)

for (const locale of locales) {
  const tag = String(locale)
  for (const option of [undefined, { numeric: 'auto' }, { style: 'short' }, { style: 'narrow', numeric: 'auto' }]) {
    const format = new Intl.RelativeTimeFormat(locale, option)
    for (const unit of ['second', 'minutes', 'hour', 'day', 'weeks', 'month', 'quarter', 'year']) console.log(tag, show(option), unit, [-2, -1, -0, 0, 1, 2, 5.5, 1e6, '3'].map((n) => format.format(n, unit)).join(' | '))
    console.log(show(format.resolvedOptions()), show(format.formatToParts(-1, 'day')), show(format.formatToParts(12345, 'month')))
  }
  for (const option of [undefined, { type: 'disjunction' }, { type: 'unit' }, { type: 'unit', style: 'narrow' }, { style: 'short' }]) {
    const format = new Intl.ListFormat(locale, option)
    console.log(tag, show(option), [[], ['a'], ['a', 'b'], ['a', 'b', 'c'], new Set(['x', 'y']), 'abcd'].map((list) => format.format(list)).join(' | '), show(format.resolvedOptions()), show(format.formatToParts(['a', 'b', 'c'])))
  }
  for (const [type, codes] of Object.entries({ language: ['en', 'fr-CA', 'zh-Hans', 'sr-Latn', 'xx', 'de-u-co-phonebk'], region: ['IT', 'US', '419', 'ZZ', 'XX'], script: ['Latn', 'Arab', 'Qaaa'], currency: ['EUR', 'jpy', 'XXX', 'QQQ'], calendar: ['gregory', 'buddhist', 'nope'], dateTimeField: ['year', 'dayPeriod', 'timeZoneName', 'weekOfYear'] })) {
    for (const option of [{}, { style: 'short' }, { style: 'narrow', fallback: 'none', languageDisplay: 'standard' }]) {
      const names = new Intl.DisplayNames(locale, { type, ...option })
      console.log(tag, type, show(option), codes.map((code) => { try { return String(names.of(code)) } catch (err) { return err.name } }).join(' | '), show(names.resolvedOptions()))
    }
  }
  const text = 'Hello, world! Ünïcödé e\u0301 👨‍👩‍👧 🇮🇹 it\'s 3.14. 日本語のテキスト。ภาษาไทยง่าย Dr. Smith went.\r\nA new line? Yes.'
  for (const option of [undefined, { granularity: 'word' }, { granularity: 'sentence' }]) {
    const segmenter = new Intl.Segmenter(locale, option)
    const segments = segmenter.segment(text)
    console.log(tag, show(option), show(segmenter.resolvedOptions()), show([...segments].map(({ segment, index, isWordLike }) => [segment, index, isWordLike])))
    console.log([-1, 0, 7, 8.9, 24, 60, text.length - 1, text.length, NaN, undefined, '3', Infinity].map((at) => show(segments.containing(at) && { ...segments.containing(at), input: 0 })).join(' '))
  }
  for (const option of [undefined, { style: 'long' }, { style: 'narrow' }, { style: 'digital' }, { hours: 'numeric', secondsDisplay: 'always' }, { style: 'digital', fractionalDigits: 2 }, { years: 'long', months: 'short', milliseconds: 'numeric' }]) {
    const format = new Intl.DurationFormat(locale, option)
    console.log(tag, show(option), [{ hours: 1, minutes: 2, seconds: 3 }, { years: 1, months: 2, weeks: 3, days: 4 }, { days: -1, hours: -2 }, { seconds: 1, milliseconds: 5, microseconds: 6, nanoseconds: 7 }, { hours: 0 }].map((duration) => format.format(duration)).join(' | '))
    console.log(show(format.resolvedOptions()), show(format.formatToParts({ hours: 1, minutes: 30 })))
  }
}

for (const tag of ['en', 'EN-latn-us', 'zh-TW', 'ar-EG-u-nu-latn-ca-islamic', 'de-DE-u-co-phonebk-kf-upper-kn', 'sl-rozaj-biske-1994', 'en-u-hc-h12-fw-mon', 'iw', 'zh-cmn-hans-cn', 'x-private', 'en-t-ja', 'und', 'i-klingon', 'en-x-a', 'ja-Latn-hepburn', 'a', 'en_US', 'en-latn-latn', '', 'en-a', 'de-1996-1996', 'root']) {
  attempt(tag, () => {
    const locale = new Intl.Locale(tag)
    const all = {}
    for (const key of ['baseName', 'language', 'script', 'region', 'calendar', 'caseFirst', 'collation', 'firstDayOfWeek', 'hourCycle', 'numeric', 'numberingSystem']) all[key] = String(locale[key])
    for (const key of ['getCalendars', 'getCollations', 'getHourCycles', 'getNumberingSystems', 'getTimeZones', 'getTextInfo', 'getWeekInfo']) all[key] = locale[key]()
    return `${locale} ${show(locale)} ${locale.maximize()} ${locale.minimize()} ${show(all)} ${locale.getTimeZones()}`
  })
  attempt(tag, () => show(Intl.getCanonicalLocales(tag)))
}
for (const option of [{}, { language: 'fr' }, { script: 'Cyrl', region: 'RU' }, { calendar: 'buddhist', collation: 'emoji', hourCycle: 'h23', caseFirst: 'false', numeric: true, numberingSystem: 'arab' }, { firstDayOfWeek: 'sun' }, { firstDayOfWeek: 1 }, { numeric: 0 }, { language: 'x' }, { region: 'Italy' }, { script: '' }, { hourCycle: 'h25' }, { caseFirst: 'none' }, { calendar: 'a' }, null, 1, 'x']) attempt(show(option), () => String(new Intl.Locale('en-Latn-US-u-kn-false', option)))
const swedish = new Intl.Locale('sv', { numeric: true })
console.log(new Intl.Collator(swedish).resolvedOptions().locale, new Intl.NumberFormat([swedish, 'en']).resolvedOptions().locale, String(new Intl.Locale(swedish, { region: 'FI' })), Intl.getCanonicalLocales([swedish, 'EN-us', 'en-US']).join(), 'ä'.localeCompare('z', swedish))
swedish.toString = () => 'de'
console.log(new Intl.Collator(swedish).resolvedOptions().locale, Object.prototype.toString.call(swedish), new Intl.Locale({ toString: () => 'it-it' }).region)

for (const key of ['calendar', 'collation', 'currency', 'numberingSystem', 'timeZone', 'unit']) attempt(key, () => { const all = Intl.supportedValuesOf(key); return `${all.length > 10} ${show(all.slice().sort()) === show(all)} ${all.slice(0, 3)}` })
attempt('values', () => Intl.supportedValuesOf('x'))
attempt('values', () => Intl.supportedValuesOf())
console.log(show(Intl.getCanonicalLocales()), show(Intl.getCanonicalLocales([])), show(Intl.getCanonicalLocales('zh-hans-cn')))
attempt('canonical', () => Intl.getCanonicalLocales(null))
attempt('canonical', () => Intl.getCanonicalLocales(['en', 'x_y']))

// Pieces of a long text come from the host in batches, and two walks over one text do not disturb each other.
const long = 'one two  three. '.repeat(500)
const words = new Intl.Segmenter('en', { granularity: 'word' }).segment(long)
let count = 0; let end = 0
for (const { segment, index, input } of words) { count++; if (index !== end || input !== long) console.log('out of place', index, end); end = index + segment.length }
const one = words[Symbol.iterator](); const two = words[Symbol.iterator]()
let same = true
for (let i = 0; i < 1000; i++) { const a = one.next().value; two.next(); const b = two.next().value; if (i % 7 === 0 && show(words.containing(a.index)) !== show(a)) same = false; if (b && long.slice(b.index, b.index + b.segment.length) !== b.segment) same = false }
console.log(count, end === long.length, same, show(new Intl.Segmenter().segment('')[Symbol.iterator]().next()), show([...new Intl.Segmenter().segment('a\ud83d\ud83d\udc4d')].map((piece) => piece.segment.length)))
const pieces = new Intl.Segmenter().segment('ab')
const SegmentsPrototype = Object.getPrototypeOf(pieces); const IteratorPrototype = Object.getPrototypeOf(pieces[Symbol.iterator]())
console.log(show(Reflect.ownKeys(SegmentsPrototype).map(String)), show(Reflect.ownKeys(IteratorPrototype).map(String)), Object.getPrototypeOf(IteratorPrototype) === Object.getPrototypeOf(Object.getPrototypeOf([][Symbol.iterator]())), Object.prototype.toString.call(pieces[Symbol.iterator]()), Object.getPrototypeOf(SegmentsPrototype) === Object.prototype, pieces[Symbol.iterator]().map((p) => p.segment).toArray().join())
console.log(show(Object.getOwnPropertyDescriptors(pieces.containing(0))))

attempt('needs new', () => Intl.Segmenter())
attempt('needs new', () => Intl.Locale('en'))
attempt('names', () => new Intl.DisplayNames('en'))
attempt('names', () => new Intl.DisplayNames('en', {}))
attempt('names', () => new Intl.DisplayNames('en', { type: 'region' }).of('Italy'))
attempt('names', () => new Intl.DisplayNames('en', { type: 'region' }).of())
attempt('names', () => new Intl.DisplayNames('en', { type: 'region', style: 'x' }))
attempt('relative', () => new Intl.RelativeTimeFormat('en').format(1, 'eon'))
attempt('relative', () => new Intl.RelativeTimeFormat('en').format(NaN, 'day'))
attempt('relative', () => new Intl.RelativeTimeFormat('en').format(1n, 'day'))
attempt('list', () => new Intl.ListFormat('en').format([1]))
attempt('list', () => new Intl.ListFormat('en').format(['a', Symbol('s')]))
attempt('list', () => new Intl.ListFormat('en').format())
attempt('list', () => new Intl.ListFormat('en', 'x'))
attempt('duration', () => new Intl.DurationFormat('en').format({ hours: 1, minutes: -1 }))
attempt('duration', () => new Intl.DurationFormat('en', { hours: 'numeric', minutes: 'long' }))
attempt('segmenter', () => new Intl.Segmenter('en', { granularity: 'x' }))
attempt('segments', () => SegmentsPrototype.containing.call({}, 0))
attempt('segments', () => SegmentsPrototype[Symbol.iterator].call({}))
attempt('segments', () => IteratorPrototype.next.call({}))
attempt('maximize', () => Intl.Locale.prototype.maximize.call({}))
attempt('language', () => Object.getOwnPropertyDescriptor(Intl.Locale.prototype, 'language').get.call('en'))
attempt('format', () => Intl.ListFormat.prototype.format.call(new Intl.RelativeTimeFormat(), []))

// A list is read by its iterator, which is closed when an item is no text.
const seen = []
const list = { [Symbol.iterator]: () => ({ i: 0, next () { seen.push('next'); return { value: ['a', 'b', 3][this.i++], done: false } }, return () { seen.push('return'); return {} } }) }
attempt('closed', () => new Intl.ListFormat('en').format(list))
console.log(seen.join())

// Capitals of languages with rules of their own.
const cases = ['istanbul İIıi', 'ΑΎΡΙΟ άνθρωπος Ρωμέικα', 'i̇́ Ì Į̀ J́ i̇', 'straße ﬁ ΌΣΟΣ', 'ǅ ŉ']
for (const locale of [undefined, 'en', 'tr', 'az-Latn', 'lt', 'el', 'el-GR', ['tr', 'en'], ['en', 'tr'], [], 'de']) console.log(String(locale), cases.map((text) => `${text.toLocaleUpperCase(locale)}/${text.toLocaleLowerCase(locale)}`).join(' | '))
attempt('case', () => 'i'.toLocaleUpperCase('x_y'))
attempt('case', () => 'i'.toLocaleUpperCase(null))
attempt('case', () => String.prototype.toLocaleLowerCase.call(12.5, 'tr'))
