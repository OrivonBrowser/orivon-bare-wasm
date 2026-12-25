#!/usr/bin/env node
// suite.mjs <uv_run_tests_a> <libuv source> <results.json> [name...]: libuv's own tests on Orivon's WASIX host, one process each
// (SHIM names the host's checkout). The host has no fork, so this starts a test's helpers itself and calls
// `uv_run_tests_a <test> <part>`. A test with a helper, or whose file names a fixed port or pipe, runs alone; the rest side by side.
import { spawn } from 'node:child_process'
import { cpSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join, resolve } from 'node:path'

const [bin, source, out, ...only] = process.argv.slice(2)
const shim = process.env.SHIM
const WIDE = Number(process.env.JOBS ?? 8)
const LIMIT = Number(process.env.LIMIT_MS ?? 30000)
const run = join(shim, 'scripts/wasix-run.mjs')

function host (args, ms, keep = 4000) {
  const dir = mkdtempSync(join(tmpdir(), 'uvt-'))
  cpSync(join(source, 'test/fixtures'), join(dir, 'test/fixtures'), { recursive: true })
  cpSync(bin, join(dir, 'program.wasm'))
  const child = spawn(process.execPath, ['--experimental-wasm-exnref', run, '--dir', dir, '--argv0', '/program.wasm', '--env', 'UV_RUN_AS_ROOT=1', resolve(bin), ...args], { stdio: ['pipe', 'pipe', 'pipe'] })
  let text = ''
  const take = (chunk) => { text = (text + chunk).slice(-keep) }
  child.stdout.on('data', take)
  child.stderr.on('data', take)
  const done = new Promise((ok) => {
    const timer = setTimeout(() => { child.kill('SIGKILL'); ok({ code: 'timeout', text }) }, ms)
    child.on('close', (code, signal) => { clearTimeout(timer); rmSync(dir, { recursive: true, force: true }); ok({ code: code ?? signal, text }) })
  })
  return { child, done }
}

const list = (await host(['--list'], LIMIT, 1e6).done).text
const tests = [...list.matchAll(/^(\w+)\s*(?:\(helpers:([^)]*)\))?$/gm)].map(([, name, helpers]) => ({ name, helpers: helpers?.trim().split(/\s+/) ?? [] }))
const files = readdirSync(join(source, 'test')).filter((f) => /^test-.*\.c$/.test(f)).map((f) => readFileSync(join(source, 'test', f), 'utf8'))
const alone = (test) => {
  if (test.helpers.length > 0) return true
  const file = files.find((text) => new RegExp(`TEST(_FS)?_IMPL\\(${test.name.replace(/_iouring$/, '')}\\)`).test(text))
  return file === undefined || /TEST_PORT|TEST_PIPENAME/.test(file)
}

const results = {}
async function one (test) {
  const helpers = test.helpers.map((name) => host([test.name, name], LIMIT + 5000))
  if (helpers.length > 0) await new Promise((ok) => setTimeout(ok, 2500))
  const { code, text } = await host([test.name, test.name], LIMIT).done
  for (const helper of helpers) helper.child.kill('SIGKILL')
  await Promise.all(helpers.map((h) => h.done))
  const state = code === 0 ? 'pass' : code === 7 ? 'skip' : 'fail'
  const reason = state === 'pass' ? '' : `${code}: ${text.trim().split('\n').filter((l) => !/^\s*at |^$/.test(l)).slice(-3).join(' | ').slice(-300)}`
  results[test.name] = { state, reason }
  console.log(`${state} ${test.name} ${reason}`)
}

const chosen = tests.filter((t) => only.length === 0 || only.includes(t.name))
const queue = chosen.filter((t) => !alone(t))
await Promise.all(Array.from({ length: WIDE }, async () => { for (let t; (t = queue.shift());) await one(t) }))
for (const t of chosen.filter(alone)) await one(t)
writeFileSync(out, JSON.stringify(results, null, 1))
const count = (s) => Object.values(results).filter((r) => r.state === s).length
console.log(`TOTAL ${chosen.length} pass ${count('pass')} skip ${count('skip')} fail ${count('fail')}`)
