#!/usr/bin/env node
// leave-out.mjs <test.js>: turns into test.skip each test that needs what this computer does not have, and prints it with the reason. Native Bare
// ends the whole file at such a test, so both sides leave out the same ones. Nothing is left out on a computer that has both.
import { readFileSync, writeFileSync } from 'node:fs'
import dgram from 'node:dgram'
import { lookup } from 'node:dns/promises'

const [file] = process.argv.slice(2)
const ipv6 = await new Promise((resolve) => {
  const socket = dgram.createSocket('udp6')
  socket.on('error', () => resolve(false))
  socket.bind(0, '::1', () => socket.close(() => resolve(true)))
})
const outside = await lookup('example.com').then(() => true, () => false)
const needs = [
  !ipv6 && ['this computer has no IPv6', /IPv6|'::1?'|udp6|family: 6\b/],
  !outside && ['this computer looks no outside name up', /example\.(com|org)|google\.com|cloudflare\.com|holepunch\.to/]
].filter(Boolean)
const parts = readFileSync(file, 'utf8').split(/^(?=test(?:\.\w+)?\()/m)
for (let i = 1; i < parts.length; i++) {
  const found = needs.find(([, pattern]) => pattern.test(parts[i]))
  if (!found || parts[i].startsWith('test.skip(')) continue
  console.log(`left out: ${parts[i].match(/^[^(]+\(\s*(['"`])(.*?)\1/)?.[2] ?? '?'} (${found[0]})`)
  parts[i] = parts[i].replace(/^test(\.\w+)?\(/, 'test.skip(')
}
writeFileSync(file, parts.join(''))
