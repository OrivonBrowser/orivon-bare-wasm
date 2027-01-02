// @ts-check
// JavaScript and TypeScript read without a parser: comments are blanked and each string is replaced by its number, so that a
// pattern on the code never matches inside either. Line breaks are kept, so a line number of the masked code is the source's.

const WORD_BEFORE_REGEX = /(?:^|[^\w$.])(?:return|typeof|instanceof|in|of|new|delete|void|throw|case|do|else|yield|await)$/

/** What stands before the `(` of a condition, after which a statement may begin. */
const CONDITION = /(?:^|[^\w$.])(?:if|while|for|with)\s*(?:await\s*)?$/

/** Whether a `/` that follows `code` opens a regular expression rather than dividing; `condition` says the last `)` closed one. */
const opensRegex = (code, condition) => {
  const before = code.slice(-12).trimEnd()
  return before === '' || /[([{,;:=!&|?+\-*%~^<>}]$/.test(before) || WORD_BEFORE_REGEX.test(before) || (condition && before.endsWith(')'))
}

/**
 * @param {string} text
 * @returns {{ code: string, strings: string[], heads: Map<number, string> }} a string literal `'x'` reads as `"0"` in `code`, its value in `strings[0]`; a template with
 * `${}` reads as a backtick pair, and `heads` has the text it starts with, by the place of its first backtick in `code`
 */
export function maskCode (text) {
  const strings = []
  const heads = new Map()
  let code = ''
  /** The depth of braces at which each open template's `${` started. */
  const templates = []
  let depth = 0
  let at = 0
  /** For each open `(`, whether it opens a condition; `closed` is the answer of the last `)`. */
  const parens = []
  let closed = false

  const blank = (end) => { code += text.slice(at, end).replace(/[^\n]/g, ' '); at = end }

  /** From after a backtick or a closing `}`: the rest of the template, to its end or its next `${`. */
  const template = (start) => {
    let end = at
    while (end < text.length && text[end] !== '`' && !(text[end] === '$' && text[end + 1] === '{')) end += text[end] === '\\' ? 2 : 1
    const inner = text.slice(at, end)
    if (start && text[end] === '`') code += `"${strings.push(inner) - 1}"`
    else if (start) heads.set(code.length, inner)
    if (!start || text[end] !== '`') code += (start ? '`' : '}') + inner.replace(/[^\n]/g, ' ') + (text[end] === '`' ? '`' : '${')
    if (text[end] === '$') { templates.push(depth); end += 1 }
    at = end + 1
  }

  while (at < text.length) {
    const char = text[at]
    const next = text[at + 1]
    if (char === '/' && next === '/') {
      const end = text.indexOf('\n', at)
      blank(end === -1 ? text.length : end)
    } else if (char === '/' && next === '*') {
      const end = text.indexOf('*/', at + 2)
      blank(end === -1 ? text.length : end + 2)
    } else if (char === '"' || char === "'") {
      let end = at + 1
      // A quote that its line does not close is no string: the text of a JSX element.
      while (end < text.length && text[end] !== char && text[end] !== '\n') end += text[end] === '\\' ? 2 : 1
      if (text[end] !== char) { code += ' '; at += 1 } else {
        code += `"${strings.push(text.slice(at + 1, end)) - 1}"`
        at = end + 1
      }
    } else if (char === '`') {
      at += 1
      template(true)
    } else if (char === '/' && opensRegex(code, closed)) {
      let end = at + 1
      let inClass = false
      while (end < text.length && text[end] !== '\n' && (inClass || text[end] !== '/')) {
        if (text[end] === '[') inClass = true
        else if (text[end] === ']') inClass = false
        end += text[end] === '\\' ? 2 : 1
      }
      if (text[end] === '/') blank(end + 1)
      else { code += char; at += 1 }
    } else if (char === '}' && templates.at(-1) === depth) {
      templates.pop()
      at += 1
      template(false)
    } else {
      if (char === '{') depth += 1
      else if (char === '}') depth -= 1
      else if (char === '(') parens.push(CONDITION.test(code.slice(-16)))
      else if (char === ')') closed = parens.pop() === true
      code += char
      at += 1
    }
  }
  return { code, strings, heads }
}

/** How a module is asked for by name: `require`, its `asset` and `addon`, and `import()`, whose promise somebody may be waiting for. */
const ASKED = /(?:\brequire(?:\.(?:asset|addon))?|\bimport)\s*\(\s*"(\d+)"/g

/** Whether `text` asks for `specifier` where the failure is caught: inside a `try`, or by `import()`. */
export function asksInTry (text, specifier) {
  if (!text.includes(specifier)) return false
  const { code, strings } = maskCode(text)
  return [...code.matchAll(ASKED)].some((match) => {
    if (strings[Number(match[1])] !== specifier) return false
    if (match[0].startsWith('import')) return true
    /** For each brace open at that place, whether it is a `try`'s. */
    const open = []
    for (const brace of code.slice(0, match.index).matchAll(/(\btry\s*)?\{|\}/g)) {
      if (brace[0] === '}') open.pop()
      else open.push(brace[1] !== undefined)
    }
    return open.includes(true)
  })
}
