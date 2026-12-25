// The Intl a script sees. The host's engine does the work (intl.c); what is here is what the language says of the objects: which options are
// read and in which order, how a value becomes a number or a text, and what the objects are made of.
//
// It runs in a script's own realm, once that script first uses Intl, which may be after it changed the built-in objects. So nothing here calls a
// method of one or reads a global: only syntax, own properties, objects without a prototype, and `host`. Nor does it read past the end of a list or of
// `arguments`, which goes on in Object.prototype: a parameter that does not count in a function's length has a default. It is compiled without its source.
(function (host) {
  'use strict'

  const {
    open, ask, comparer, parse, record, json, string, number, object, primitive, slice, isArray, prototypeOf, fail, create, fill, state, define, methods
  } = host
  const { toStringTag, iterator } = Symbol
  const LEGACY = Symbol('IntlLegacyConstructedSymbol')

  // The numbers of INTERFACES.md, C8: services, then operations.
  const COLLATOR = 1
  const NUMBER_FORMAT = 2
  const DATE_TIME_FORMAT = 3
  const PLURAL_RULES = 4
  const RELATIVE_TIME_FORMAT = 5
  const LIST_FORMAT = 6
  const DISPLAY_NAMES = 7
  const SEGMENTER = 8
  const DURATION_FORMAT = 9
  // Objects that are only here.
  const LOCALE = 100
  const SEGMENTS = 101
  const SEGMENT_ITERATOR = 102

  const SUPPORTED = 3
  const OPEN = 4
  const SEGMENT = 5
  const CANONICAL = 16
  const RESOLVED = 17
  const FORMAT = 18
  const PARTS = 19
  const RANGE = 20
  const RANGE_PARTS = 21
  const SELECT = 22
  const SELECT_RANGE = 23
  const OF = 24
  const PIECE_AT = 25
  const PIECES_FROM = 26
  const DESCRIBE_LOCALE = 27
  const MAXIMIZED = 28
  const MINIMIZED = 29
  const CALENDARS = 30
  const COLLATIONS = 31
  const HOUR_CYCLES = 32
  const NUMBERING_SYSTEMS = 33
  const TIME_ZONES = 34
  const TEXT_INFO = 35
  const WEEK_INFO = 36
  const VALUES = 37
  const DEFAULT_LOCALE = 38

  // The flags of define().
  const CONFIGURABLE = 1
  const HIDDEN = 3

  const isObject = (value) => (typeof value === 'object' && value !== null) || typeof value === 'function'

  // Locales

  function canonical (locales) {
    const tags = { __proto__: null }
    if (locales === undefined) return tags
    let count = 0
    const add = (value) => {
      if (typeof value !== 'string' && !isObject(value)) fail('TypeError', 'Language ID should be string or object.')
      const locale = state(value, LOCALE)
      const tag = locale === undefined ? ask(CANONICAL, 0, string(value)) : locale.tag
      for (let i = 0; i < count; i++) if (tags[i] === tag) return
      tags[count++] = tag
    }
    if (typeof locales === 'string' || state(locales, LOCALE) !== undefined) {
      add(locales)
      return tags
    }
    const list = object(locales)
    let length = number(list.length)
    if (length > 2 ** 53 - 1) length = 2 ** 53 - 1
    for (let i = 0; i < length - (length % 1); i++) if (i in list) add(list[i])
    return tags
  }

  // Options. Each is its name, then what it may be: some texts, `true` for a yes or no, 0 for a number, or nothing for any text. A number goes to the
  // host as the script wrote it: only an object becomes a number here, since that may call the script.

  const MATCHER = ['localeMatcher', 'lookup', 'best fit']

  function read (service, options, list) {
    const found = { __proto__: null }
    for (let i = 0; i < list.length; i++) {
      const option = list[i]
      const name = option[0]
      // Past its end a list goes on in Object.prototype, where a script may have put something.
      const first = option.length > 1 ? option[1] : undefined
      let value = options[name]
      if (value === undefined) continue
      if (first === true) {
        value = !!value
      } else if (first === 0) {
        if (typeof value === 'symbol' || typeof value === 'bigint' || isObject(value)) value = number(value)
        if (typeof value === 'number' && value - value !== 0) value = string(value)
      } else if (first === GROUPING) {
        value = value === true || (value && string(value))
        if (!value) value = false
      } else {
        value = string(value)
        let known = option.length === 1
        for (let j = 1; j < option.length; j++) if (option[j] === value) known = true
        if (!known) outOfRange(value, service, name)
      }
      found[name] = value
    }
    return found
  }

  function outOfRange (value, service, name) {
    fail('RangeError', 'Value ' + value + ' out of range for ' + service + ' options property ' + name)
  }

  // A constructor of the first kind takes anything but null for its options; the later ones take an object.
  function anyOptions (service, options) {
    if (options === undefined) return { __proto__: null }
    if (options === null) fail('TypeError', service + ' called on null or undefined')
    return object(options)
  }
  function objectOptions (service, options) {
    if (options === undefined) return { __proto__: null }
    if (!isObject(options)) fail('TypeError', 'invalid_argument')
    return options
  }

  const request = (locales, options) => json({ __proto__: null, locales, options })

  function supported (kind, service, locales, options) {
    const tags = canonical(locales)
    return parse(ask(SUPPORTED, kind, request(tags, read(service, anyOptions(service, options), [MATCHER]))))
  }

  // What a method's arguments are in a request: a JSON list, where a number that JSON has no word for is {"n":"NaN"} and a BigInt {"b":"12"}.

  function numeric (value) {
    if (value - value !== 0 || (value === 0 && 1 / value < 0)) return '{"n":"' + (value === 0 ? '-0' : value) + '"}'
    return '' + value
  }

  // A number of Intl: a text keeps all its digits.
  function mathematical (value) {
    if (isObject(value)) value = primitive(value)
    if (typeof value === 'number') return numeric(value)
    if (typeof value === 'bigint') return '{"b":"' + value + '"}'
    if (typeof value === 'string') return json(value)
    return numeric(number(value))
  }

  // Classes

  const Intl = {}

  function addClass (Class, name, members) {
    const prototype = Class.prototype
    methods(prototype, members)
    define(prototype, toStringTag, 'Intl.' + name, CONFIGURABLE)
    define(Class, 'prototype', prototype, 0)
    define(Intl, name, Class, HIDDEN)
  }

  const described = (symbol) => {
    const words = symbol.description
    return words === undefined ? '' : words
  }

  // As V8 names it in an error.
  function receiver (self) {
    if (!isObject(self)) return typeof self === 'symbol' ? 'Symbol(' + described(self) + ')' : string(self)
    if (isArray(self)) return '[object Array]'
    try {
      const Class = self.constructor
      return typeof Class === 'function' && typeof Class.name === 'string' && Class.name !== '' ? '#<' + Class.name + '>' : '#<Object>'
    } catch {
      return '#<Object>'
    }
  }

  function known (self, kind, name) {
    const found = state(self, kind)
    if (found === undefined) fail('TypeError', 'Method ' + name + ' called on incompatible receiver ' + receiver(self))
    return found
  }

  const needsNew = (service) => fail('TypeError', 'Constructor ' + service + " requires 'new'")

  // The first three classes may be called without `new`. Two of them then fill an object that has their prototype already, under a symbol.
  function legacy (self, Class, made) {
    if (!isObject(self) || !(self instanceof Class)) return made
    define(self, LEGACY, made, 0)
    return self
  }
  function unwrapped (self, Class, kind, name) {
    if (state(self, kind) === undefined && isObject(self) && self instanceof Class) self = self[LEGACY]
    return known(self, kind, name)
  }

  const resolved = (handle) => parse(ask(RESOLVED, handle, ''))
  const parts = (handle, text) => parse(ask(PARTS, handle, text))

  // Intl.getCanonicalLocales, Intl.supportedValuesOf

  methods(Intl, {
    getCanonicalLocales (locales) {
      const tags = canonical(locales)
      const list = []
      for (let i = 0; tags[i] !== undefined; i++) define(list, i, tags[i], 7)
      return list
    },
    supportedValuesOf (key) {
      return parse(ask(VALUES, 0, string(key)))
    }
  })

  // Intl.DateTimeFormat

  const DATE_OPTIONS = [
    MATCHER, ['calendar'], ['numberingSystem'], ['hour12', true], ['hourCycle', 'h11', 'h12', 'h23', 'h24'], ['timeZone'],
    ['weekday', 'narrow', 'short', 'long'], ['era', 'narrow', 'short', 'long'], ['year', '2-digit', 'numeric'],
    ['month', '2-digit', 'numeric', 'narrow', 'short', 'long'], ['day', '2-digit', 'numeric'], ['dayPeriod', 'narrow', 'short', 'long'],
    ['hour', '2-digit', 'numeric'], ['minute', '2-digit', 'numeric'], ['second', '2-digit', 'numeric'], ['fractionalSecondDigits', 0],
    ['timeZoneName', 'short', 'long', 'shortOffset', 'longOffset', 'shortGeneric', 'longGeneric'], ['formatMatcher', 'basic', 'best fit'],
    ['dateStyle', 'full', 'long', 'medium', 'short'], ['timeStyle', 'full', 'long', 'medium', 'short']
  ]

  const DATE = 1
  const TIME = 2

  // `part` is what a locale method of Date asks for: DATE, TIME or both, 0 for a DateTimeFormat, which fills in what it lacks itself.
  function dateRequest (service, locales, options, part) {
    const tags = canonical(locales)
    const found = read(service, anyOptions(service, options), DATE_OPTIONS)
    if (part !== 0) {
      const { weekday, era, year, month, day, dayPeriod, hour, minute, second, fractionalSecondDigits, timeZoneName, dateStyle, timeStyle } = found
      const hasDate = weekday !== undefined || year !== undefined || month !== undefined || day !== undefined
      const hasTime = dayPeriod !== undefined || hour !== undefined || minute !== undefined || second !== undefined || fractionalSecondDigits !== undefined
      if (dateStyle !== undefined || timeStyle !== undefined) {
        if (hasDate || hasTime || era !== undefined || timeZoneName !== undefined) fail('TypeError', 'Invalid option : option')
        if (part === DATE && timeStyle !== undefined) fail('TypeError', 'Invalid option : timeStyle')
        if (part === TIME && dateStyle !== undefined) fail('TypeError', 'Invalid option : dateStyle')
      } else {
        if (!((part & DATE) !== 0 && hasDate) && !((part & TIME) !== 0 && hasTime)) {
          if ((part & DATE) !== 0) found.year = found.month = found.day = 'numeric'
          if ((part & TIME) !== 0) found.hour = found.minute = found.second = 'numeric'
        }
      }
    }
    return request(tags, found)
  }

  // The time a method was given: `null` stands for undefined, which is now for some of them.
  const time = (value) => value === undefined ? 'null' : numeric(number(value))

  function DateTimeFormat (locales = undefined, options = undefined) {
    const format = create(new.target === undefined ? DateTimeFormat : new.target, DateTimeFormat.prototype, DATE_TIME_FORMAT)
    fill(format, { __proto__: null, handle: open(OPEN, DATE_TIME_FORMAT, dateRequest('Intl.DateTimeFormat', locales, options, 0)), format: undefined })
    return new.target === undefined ? legacy(this, DateTimeFormat, format) : format
  }

  addClass(DateTimeFormat, 'DateTimeFormat', {
    resolvedOptions () {
      return resolved(unwrapped(this, DateTimeFormat, DATE_TIME_FORMAT, 'Intl.DateTimeFormat.prototype.resolvedOptions').handle)
    },
    formatToParts (date) {
      return parts(known(this, DATE_TIME_FORMAT, 'Intl.DateTimeFormat.prototype.formatToParts').handle, '[' + time(date) + ']')
    },
    get format () {
      const self = unwrapped(this, DateTimeFormat, DATE_TIME_FORMAT, 'UnwrapDateTimeFormat')
      if (self.format === undefined) {
        const { handle } = self
        self.format = (date) => ask(FORMAT, handle, '[' + time(date) + ']')
      }
      return self.format
    },
    formatRange (startDate, endDate) {
      const { handle } = known(this, DATE_TIME_FORMAT, 'Intl.DateTimeFormat.prototype.formatRange')
      return ask(RANGE, handle, dateRange(startDate, endDate))
    },
    formatRangeToParts (startDate, endDate) {
      const { handle } = known(this, DATE_TIME_FORMAT, 'Intl.DateTimeFormat.prototype.formatRangeToParts')
      return parse(ask(RANGE_PARTS, handle, dateRange(startDate, endDate)))
    }
  })

  function dateRange (start, end) {
    if (start === undefined || end === undefined) fail('TypeError', 'Invalid time value')
    return '[' + time(start) + ',' + time(end) + ']'
  }

  // Intl.NumberFormat

  const GROUPING = 1
  const INTEGER = ['minimumIntegerDigits', 0]
  const FRACTION = ['minimumFractionDigits', 0]
  const MOST_FRACTION = ['maximumFractionDigits', 0]
  const SIGNIFICANT = ['minimumSignificantDigits', 0]
  const MOST_SIGNIFICANT = ['maximumSignificantDigits', 0]
  const INCREMENT = ['roundingIncrement', 0]
  const ROUNDING = ['roundingMode', 'ceil', 'floor', 'expand', 'trunc', 'halfCeil', 'halfFloor', 'halfExpand', 'halfTrunc', 'halfEven']
  const PRIORITY = ['roundingPriority', 'auto', 'morePrecision', 'lessPrecision']
  const TRAILING = ['trailingZeroDisplay', 'auto', 'stripIfInteger']
  const NOTATION = ['notation', 'standard', 'scientific', 'engineering', 'compact']
  const COMPACT = ['compactDisplay', 'short', 'long']
  const NUMBER_OPTIONS = [
    MATCHER, ['numberingSystem'], ['style', 'decimal', 'percent', 'currency', 'unit'], ['currency'], ['currencyDisplay', 'code', 'symbol', 'narrowSymbol', 'name'],
    ['currencySign', 'standard', 'accounting'], ['unit'], ['unitDisplay', 'short', 'narrow', 'long'], NOTATION, INTEGER, FRACTION,
    MOST_FRACTION, SIGNIFICANT, MOST_SIGNIFICANT, INCREMENT, ROUNDING, PRIORITY, TRAILING, COMPACT, ['useGrouping', GROUPING],
    ['signDisplay', 'auto', 'never', 'always', 'exceptZero', 'negative']
  ]
  const numberRequest = (service, locales, options) => request(canonical(locales), read(service, anyOptions(service, options), NUMBER_OPTIONS))

  function NumberFormat (locales = undefined, options = undefined) {
    const format = create(new.target === undefined ? NumberFormat : new.target, NumberFormat.prototype, NUMBER_FORMAT)
    fill(format, { __proto__: null, handle: open(OPEN, NUMBER_FORMAT, numberRequest('Intl.NumberFormat', locales, options)), format: undefined })
    return new.target === undefined ? legacy(this, NumberFormat, format) : format
  }

  addClass(NumberFormat, 'NumberFormat', {
    resolvedOptions () {
      return resolved(unwrapped(this, NumberFormat, NUMBER_FORMAT, 'Intl.NumberFormat.prototype.resolvedOptions').handle)
    },
    formatToParts (value) {
      return parts(known(this, NUMBER_FORMAT, 'Intl.NumberFormat.prototype.formatToParts').handle, '[' + mathematical(value) + ']')
    },
    get format () {
      const self = unwrapped(this, NumberFormat, NUMBER_FORMAT, 'UnwrapNumberFormat')
      if (self.format === undefined) {
        const { handle } = self
        self.format = (value) => ask(FORMAT, handle, '[' + mathematical(value) + ']')
      }
      return self.format
    },
    formatRange (start, end) {
      const { handle } = known(this, NUMBER_FORMAT, 'Intl.NumberFormat.prototype.formatRange')
      return ask(RANGE, handle, numberRange(start, end))
    },
    formatRangeToParts (start, end) {
      const { handle } = known(this, NUMBER_FORMAT, 'Intl.NumberFormat.prototype.formatRangeToParts')
      return parse(ask(RANGE_PARTS, handle, numberRange(start, end)))
    }
  })

  function numberRange (start, end) {
    if (start === undefined) fail('TypeError', 'Invalid start : undefined')
    if (end === undefined) fail('TypeError', 'Invalid end : undefined')
    return '[' + mathematical(start) + ',' + mathematical(end) + ']'
  }

  // Intl.Collator

  const COLLATOR_OPTIONS = [
    ['usage', 'sort', 'search'], MATCHER, ['collation'], ['numeric', true], ['caseFirst', 'upper', 'lower', 'false'],
    ['sensitivity', 'base', 'accent', 'case', 'variant'], ['ignorePunctuation', true]
  ]
  const collatorRequest = (service, locales, options) => request(canonical(locales), read(service, anyOptions(service, options), COLLATOR_OPTIONS))

  function Collator (locales = undefined, options = undefined) {
    const collator = create(new.target === undefined ? Collator : new.target, Collator.prototype, COLLATOR)
    return fill(collator, { __proto__: null, handle: open(OPEN, COLLATOR, collatorRequest('Intl.Collator', locales, options)), compare: undefined })
  }

  addClass(Collator, 'Collator', {
    resolvedOptions () {
      return resolved(known(this, COLLATOR, 'Intl.Collator.prototype.resolvedOptions').handle)
    },
    get compare () {
      const collator = known(this, COLLATOR, 'get Intl.Collator.prototype.compare')
      if (collator.compare === undefined) collator.compare = comparer(collator.handle)
      return collator.compare
    }
  })

  // The classes that need `new` and hold nothing but what the host opened.

  function make (target, prototype, kind, service, locales, options, list, optionsOf) {
    const made = create(target, prototype, kind)
    return fill(made, { __proto__: null, handle: open(OPEN, kind, request(canonical(locales), read(service, optionsOf(service, options), list))) })
  }

  // Intl.PluralRules

  const PLURAL_OPTIONS = [
    MATCHER, ['type', 'cardinal', 'ordinal'], NOTATION, COMPACT, INTEGER, FRACTION, MOST_FRACTION, SIGNIFICANT, MOST_SIGNIFICANT, INCREMENT, ROUNDING, PRIORITY,
    TRAILING
  ]

  function PluralRules (locales = undefined, options = undefined) {
    if (new.target === undefined) needsNew('Intl.PluralRules')
    return make(new.target, PluralRules.prototype, PLURAL_RULES, 'Intl.PluralRules', locales, options, PLURAL_OPTIONS, anyOptions)
  }

  addClass(PluralRules, 'PluralRules', {
    resolvedOptions () {
      return resolved(known(this, PLURAL_RULES, 'Intl.PluralRules.prototype.resolvedOptions').handle)
    },
    select (value) {
      const { handle } = known(this, PLURAL_RULES, 'Intl.PluralRules.prototype.select')
      return ask(SELECT, handle, '[' + numeric(number(value)) + ']')
    },
    selectRange (start, end) {
      const { handle } = known(this, PLURAL_RULES, 'Intl.PluralRules.prototype.selectRange')
      if (start === undefined) fail('TypeError', 'Invalid startRange : undefined')
      if (end === undefined) fail('TypeError', 'Invalid endRange : undefined')
      return ask(SELECT_RANGE, handle, '[' + numeric(number(start)) + ',' + numeric(number(end)) + ']')
    }
  })

  // Intl.RelativeTimeFormat

  const RELATIVE_OPTIONS = [MATCHER, ['numberingSystem'], ['style', 'long', 'short', 'narrow'], ['numeric', 'always', 'auto']]

  function RelativeTimeFormat (locales = undefined, options = undefined) {
    if (new.target === undefined) needsNew('Intl.RelativeTimeFormat')
    return make(new.target, RelativeTimeFormat.prototype, RELATIVE_TIME_FORMAT, 'Intl.RelativeTimeFormat', locales, options, RELATIVE_OPTIONS, anyOptions)
  }

  const relative = (value, unit) => '[' + numeric(number(value)) + ',' + json(string(unit)) + ']'

  addClass(RelativeTimeFormat, 'RelativeTimeFormat', {
    resolvedOptions () {
      return resolved(known(this, RELATIVE_TIME_FORMAT, 'Intl.RelativeTimeFormat.prototype.resolvedOptions').handle)
    },
    format (value, unit) {
      return ask(FORMAT, known(this, RELATIVE_TIME_FORMAT, 'Intl.RelativeTimeFormat.prototype.format').handle, relative(value, unit))
    },
    formatToParts (value, unit) {
      return parts(known(this, RELATIVE_TIME_FORMAT, 'Intl.RelativeTimeFormat.prototype.formatToParts').handle, relative(value, unit))
    }
  })

  // Intl.ListFormat

  const LIST_OPTIONS = [MATCHER, ['type', 'conjunction', 'disjunction', 'unit'], ['style', 'long', 'short', 'narrow']]

  function ListFormat (locales = undefined, options = undefined) {
    if (new.target === undefined) needsNew('Intl.ListFormat')
    return make(new.target, ListFormat.prototype, LIST_FORMAT, 'Intl.ListFormat', locales, options, LIST_OPTIONS, objectOptions)
  }

  function texts (list) {
    const all = { __proto__: null }
    let count = 0
    if (list !== undefined) {
      for (const item of list) {
        if (typeof item !== 'string') fail('TypeError', 'Iterable yielded ' + (isObject(item) ? receiver(item) : typeof item === 'symbol' ? 'Symbol(' + described(item) + ')' : string(item)) + ' which is not a string')
        all[count++] = item
      }
    }
    return '[{"l":' + json(all) + '}]'
  }

  addClass(ListFormat, 'ListFormat', {
    resolvedOptions () {
      return resolved(known(this, LIST_FORMAT, 'Intl.ListFormat.prototype.resolvedOptions').handle)
    },
    format (list) {
      return ask(FORMAT, known(this, LIST_FORMAT, 'Intl.ListFormat.prototype.format').handle, texts(list))
    },
    formatToParts (list) {
      return parts(known(this, LIST_FORMAT, 'Intl.ListFormat.prototype.formatToParts').handle, texts(list))
    }
  })

  // Intl.Locale: a tag, and what the host tells of it.

  const LOCALE_OPTIONS = [
    ['language'], ['script'], ['region'], ['variants'], ['calendar'], ['collation'], ['firstDayOfWeek'], ['hourCycle', 'h11', 'h12', 'h23', 'h24'],
    ['caseFirst', 'upper', 'lower', 'false'], ['numeric', true], ['numberingSystem']
  ]
  const describe = (tag, options) => record(ask(DESCRIBE_LOCALE, 0, json({ __proto__: null, tag, options })))

  function Locale (tag, options = undefined) {
    if (new.target === undefined) needsNew('Intl.Locale')
    const locale = create(new.target, Locale.prototype, LOCALE)
    if (typeof tag !== 'string' && !isObject(tag)) fail('TypeError', "First argument to Intl.Locale constructor can't be empty or missing")
    const other = state(tag, LOCALE)
    const text = other === undefined ? string(tag) : other.tag
    return fill(locale, describe(text, read('locale', anyOptions('Intl.Locale', options), LOCALE_OPTIONS)))
  }

  const localeOf = (self, name) => known(self, LOCALE, 'Intl.Locale.prototype.' + name)
  const localeInfo = (self, name, op) => {
    const text = ask(op, 0, localeOf(self, name).tag)
    return text === '' ? undefined : parse(text)
  }

  addClass(Locale, 'Locale', {
    toString () { return localeOf(this, 'toString').tag },
    maximize () { return fill(create(undefined, Locale.prototype, LOCALE), describe(ask(MAXIMIZED, 0, localeOf(this, 'maximize').tag))) },
    minimize () { return fill(create(undefined, Locale.prototype, LOCALE), describe(ask(MINIMIZED, 0, localeOf(this, 'minimize').tag))) },
    get language () { return localeOf(this, 'language').language },
    get script () { return localeOf(this, 'script').script },
    get region () { return localeOf(this, 'region').region },
    get variants () { return localeOf(this, 'variants').variants },
    get baseName () { return localeOf(this, 'baseName').baseName },
    get calendar () { return localeOf(this, 'calendar').calendar },
    get caseFirst () { return localeOf(this, 'caseFirst').caseFirst },
    get collation () { return localeOf(this, 'collation').collation },
    get firstDayOfWeek () { return localeOf(this, 'firstDayOfWeek').firstDayOfWeek },
    get hourCycle () { return localeOf(this, 'hourCycle').hourCycle },
    get numeric () { return localeOf(this, 'numeric').numeric },
    get numberingSystem () { return localeOf(this, 'numberingSystem').numberingSystem },
    getCalendars () { return localeInfo(this, 'getCalendars', CALENDARS) },
    getCollations () { return localeInfo(this, 'getCollations', COLLATIONS) },
    getHourCycles () { return localeInfo(this, 'getHourCycles', HOUR_CYCLES) },
    getNumberingSystems () { return localeInfo(this, 'getNumberingSystems', NUMBERING_SYSTEMS) },
    getTimeZones () { return localeInfo(this, 'getTimeZones', TIME_ZONES) },
    getTextInfo () { return localeInfo(this, 'getTextInfo', TEXT_INFO) },
    getWeekInfo () { return localeInfo(this, 'getWeekInfo', WEEK_INFO) }
  })

  // Intl.DisplayNames

  const NAMES_OPTIONS = [
    MATCHER, ['style', 'narrow', 'short', 'long'], ['type', 'language', 'region', 'script', 'currency', 'calendar', 'dateTimeField'], ['fallback', 'code', 'none'],
    ['languageDisplay', 'dialect', 'standard']
  ]

  function DisplayNames (locales, options) {
    if (new.target === undefined) needsNew('Intl.DisplayNames')
    return make(new.target, DisplayNames.prototype, DISPLAY_NAMES, 'Intl.DisplayNames', locales, options, NAMES_OPTIONS, objectOptions)
  }

  addClass(DisplayNames, 'DisplayNames', {
    resolvedOptions () {
      return resolved(known(this, DISPLAY_NAMES, 'Intl.DisplayNames.prototype.resolvedOptions').handle)
    },
    of (code) {
      const name = ask(OF, known(this, DISPLAY_NAMES, 'Intl.DisplayNames.prototype.of').handle, '[' + json(string(code)) + ']')
      return name === '' ? undefined : name
    }
  })

  // Intl.Segmenter: the host finds the pieces of a text; the script gets each with the text it is of.

  const SEGMENTER_OPTIONS = [MATCHER, ['granularity', 'grapheme', 'word', 'sentence']]

  function Segmenter (locales = undefined, options = undefined) {
    if (new.target === undefined) needsNew('Intl.Segmenter')
    return make(new.target, Segmenter.prototype, SEGMENTER, 'Intl.Segmenter', locales, options, SEGMENTER_OPTIONS, objectOptions)
  }

  const piece = (segment, index, input, isWordLike) => isWordLike === null ? { segment, index, input } : { segment, index, input, isWordLike }

  const segmentsPrototype = {}
  methods(segmentsPrototype, {
    containing (index) {
      const { handle, input } = known(this, SEGMENTS, '%Segments.prototype%.containing')
      const found = ask(PIECE_AT, handle, '' + number(index))
      if (found === '') return undefined
      const at = parse(found)
      return piece(at[0], at[1], input, at[2])
    },
    [iterator] () {
      const { handle, input } = known(this, SEGMENTS, '%SegmentIsPrototype%[@@iterator]')
      return fill(create(undefined, segmentIteratorPrototype, SEGMENT_ITERATOR), { __proto__: null, handle, input, index: 0, next: 0, pieces: undefined })
    }
  })

  const segmentIteratorPrototype = { __proto__: prototypeOf(prototypeOf((function * () {}).prototype)) }
  methods(segmentIteratorPrototype, {
    next () {
      const self = known(this, SEGMENT_ITERATOR, '%SegmentIterator.prototype%.next')
      if (self.pieces === undefined || self.next === self.pieces.length) {
        self.pieces = self.index === self.input.length ? undefined : parse(ask(PIECES_FROM, self.handle, '' + self.index))
        self.next = 0
        if (self.pieces === undefined) return { value: undefined, done: true }
      }
      const segment = self.pieces[self.next]
      const value = piece(segment, self.index, self.input, self.pieces[self.next + 1])
      self.next += 2
      self.index += segment.length
      return { value, done: false }
    }
  })
  define(segmentIteratorPrototype, toStringTag, 'Segmenter String Iterator', CONFIGURABLE)

  addClass(Segmenter, 'Segmenter', {
    resolvedOptions () {
      return resolved(known(this, SEGMENTER, 'Intl.Segmenter.prototype.resolvedOptions').handle)
    },
    segment (input) {
      const { handle } = known(this, SEGMENTER, 'Intl.Segmenter.prototype.segment')
      input = string(input)
      return fill(create(undefined, segmentsPrototype, SEGMENTS), { __proto__: null, handle: open(SEGMENT, handle, input), input })
    }
  })

  // Intl.DurationFormat

  const DURATION_OPTIONS = [
    MATCHER, ['numberingSystem'], ['style', 'long', 'short', 'narrow', 'digital'], ['years'], ['yearsDisplay'], ['months'], ['monthsDisplay'], ['weeks'],
    ['weeksDisplay'], ['days'], ['daysDisplay'], ['hours'], ['hoursDisplay'], ['minutes'], ['minutesDisplay'], ['seconds'], ['secondsDisplay'], ['milliseconds'],
    ['millisecondsDisplay'], ['microseconds'], ['microsecondsDisplay'], ['nanoseconds'], ['nanosecondsDisplay'], ['fractionalDigits', 0]
  ]
  const DURATION_FIELDS = ['days', 'hours', 'microseconds', 'milliseconds', 'minutes', 'months', 'nanoseconds', 'seconds', 'weeks', 'years']

  function DurationFormat (locales = undefined, options = undefined) {
    if (new.target === undefined) needsNew('Intl.DurationFormat')
    return make(new.target, DurationFormat.prototype, DURATION_FORMAT, 'Intl.DurationFormat', locales, options, DURATION_OPTIONS, objectOptions)
  }

  function duration (value) {
    if (typeof value === 'symbol' || typeof value === 'bigint') value = undefined
    if (!isObject(value)) return value === undefined ? '[null]' : '[' + (typeof value === 'number' ? numeric(value) : json({ __proto__: null, o: value })) + ']'
    const fields = { __proto__: null }
    for (let i = 0; i < DURATION_FIELDS.length; i++) {
      const name = DURATION_FIELDS[i]
      let field = value[name]
      if (field === undefined) continue
      field = number(field)
      fields[name] = field - field === 0 ? field : string(field)
    }
    return '[' + json({ __proto__: null, o: fields }) + ']'
  }

  addClass(DurationFormat, 'DurationFormat', {
    resolvedOptions () {
      return resolved(known(this, DURATION_FORMAT, 'Intl.DurationFormat.prototype.resolvedOptions').handle)
    },
    format (value) {
      return ask(FORMAT, known(this, DURATION_FORMAT, 'Intl.DurationFormat.prototype.format').handle, duration(value))
    },
    formatToParts (value) {
      return parts(known(this, DURATION_FORMAT, 'Intl.DurationFormat.prototype.formatToParts').handle, duration(value))
    }
  })

  methods(DateTimeFormat, { supportedLocalesOf (locales, options = undefined) { return supported(DATE_TIME_FORMAT, 'Intl.DateTimeFormat', locales, options) } })
  methods(NumberFormat, { supportedLocalesOf (locales, options = undefined) { return supported(NUMBER_FORMAT, 'Intl.NumberFormat', locales, options) } })
  methods(Collator, { supportedLocalesOf (locales, options = undefined) { return supported(COLLATOR, 'Intl.Collator', locales, options) } })
  methods(PluralRules, { supportedLocalesOf (locales, options = undefined) { return supported(PLURAL_RULES, 'Intl.PluralRules', locales, options) } })
  methods(RelativeTimeFormat, { supportedLocalesOf (locales, options = undefined) { return supported(RELATIVE_TIME_FORMAT, 'Intl.RelativeTimeFormat', locales, options) } })
  methods(ListFormat, { supportedLocalesOf (locales, options = undefined) { return supported(LIST_FORMAT, 'Intl.ListFormat', locales, options) } })
  methods(DisplayNames, { supportedLocalesOf (locales, options = undefined) { return supported(DISPLAY_NAMES, 'Intl.DisplayNames', locales, options) } })
  methods(Segmenter, { supportedLocalesOf (locales, options = undefined) { return supported(SEGMENTER, 'Intl.Segmenter', locales, options) } })
  methods(DurationFormat, { supportedLocalesOf (locales, options = undefined) { return supported(DURATION_FORMAT, 'Intl.DurationFormat', locales, options) } })
  define(Intl, toStringTag, 'Intl', CONFIGURABLE)

  // The locale methods open the same few objects again and again, one of them in the function a sort calls. The last ones stay open.

  const MOST_KEPT = 64
  let kept = { __proto__: null }
  let keptCount = 0

  function keep (key, handle) {
    if (keptCount++ === MOST_KEPT) {
      kept = { __proto__: null }
      keptCount = 1
    }
    return (kept[key] = handle)
  }

  function shared (kind, locales, options, requestOf, service, part) {
    // Without options a locale's name says it all, and none of its text need be read again.
    const short = options === undefined && (locales === undefined || typeof locales === 'string') ? kind + '/' + part + '/' + (locales === undefined ? '' : locales) : undefined
    if (short !== undefined && kept[short] !== undefined) return kept[short]
    const text = requestOf(service, locales, options, part)
    const key = kind + text
    const handle = kept[key] === undefined ? keep(key, open(OPEN, kind, text)) : kept[key]
    return short === undefined ? handle : keep(short, handle)
  }

  const DATE_METHODS = [undefined, 'Date.prototype.toLocaleDateString', 'Date.prototype.toLocaleTimeString', 'Date.prototype.toLocaleString']
  const LANGUAGES = ['az', 'el', 'lt', 'tr']

  return {
    __proto__: null,
    Intl,
    collatorOf: (locales, options) => shared(COLLATOR, locales, options, collatorRequest, 'String.prototype.localeCompare', 0),
    numberText (value, locales, options) {
      const service = typeof value === 'bigint' ? 'BigInt.prototype.toLocaleString' : 'Number.prototype.toLocaleString'
      return ask(FORMAT, shared(NUMBER_FORMAT, locales, options, numberRequest, service, 0), '[' + mathematical(value) + ']')
    },
    dateText: (value, part, locales, options) =>
      ask(FORMAT, shared(DATE_TIME_FORMAT, locales, options, dateRequest, DATE_METHODS[part], part), '[' + numeric(value) + ']'),
    // The number of the language that changes case in a way of its own, else -1.
    languageOf (locales) {
      const tag = canonical(locales)[0]
      const language = slice(tag === undefined ? ask(DEFAULT_LOCALE, 0, '') : tag, 0, 3)
      for (let i = 0; i < LANGUAGES.length; i++) if (language === LANGUAGES[i] || language === LANGUAGES[i] + '-') return i
      return -1
    }
  }
})
