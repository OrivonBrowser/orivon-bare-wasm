// drive.py's steps against a tab of the runner (tabd.sh start, TABD_SOCKET): node drive.mjs <program.wasm> [args].
import { connect } from 'node:net'
import { readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { constants } from 'node:os'
const args = process.argv.slice(3)
const steps = args.length === 0 ? JSON.parse(readFileSync(new URL('steps.json', import.meta.url))) : [['ready-default', { send: ['\u0003'] }]]
const frame = (kind, bytes) => { const head = Buffer.alloc(5); head[0] = kind; head.writeUInt32LE(bytes.length, 1); return Buffer.concat([head, bytes]) }
const sleep = (s) => new Promise((done) => setTimeout(done, s * 1000))
const socket = connect(process.env.TABD_SOCKET)
socket.write(`${JSON.stringify({ env: [], program: resolve(process.argv[2]), argv0: 'page_tty', args, terminal: { columns: 80, rows: 24 } })}\n`)
let kept = Buffer.alloc(0); let out = ''; let ended
socket.on('data', (chunk) => {
  kept = Buffer.concat([kept, chunk])
  while (kept.length >= 5 && kept.length >= 5 + kept.readUInt32LE(1)) {
    const size = kept.readUInt32LE(1); const kind = kept[0]; const bytes = kept.subarray(5, 5 + size); kept = kept.subarray(5 + size)
    if (kind === 1 || kind === 2) out += bytes.toString('latin1')
    else if (kind === 8) socket.write(frame(8, Buffer.alloc(0)))
    else if (kind === 9) { ended = JSON.parse(bytes.toString()); socket.write(frame(8, Buffer.alloc(0))) }
  }
})
let seen = 0
for (const [wait, act] of steps) {
  for (let i = 0; wait !== '' && !out.includes(wait, seen) && i < 150 && ended === undefined; i++) await sleep(0.1)
  if (wait !== '') {
    if (!out.includes(wait, seen)) { out += `\nMISSING ${wait}\n`; break }
    seen = out.indexOf(wait, seen) + wait.length; await sleep(0.15)
  }
  if (act.sleep !== undefined) await sleep(act.sleep)
  if (act.send !== undefined) socket.write(frame(0, Buffer.from(act.send.join(''), 'latin1')))
  if (act.paste !== undefined) socket.write(frame(0, Buffer.from(Uint8Array.from({ length: act.paste }, (_, i) => 65 + i % 26))))
  if (act.lines !== undefined) socket.write(frame(0, Buffer.from(Array.from({ length: act.lines }, (_, i) => `line ${String(i).padStart(6, '0')} of the paste\r`).join(''))))
  if (act.resize !== undefined) socket.write(frame(3, Buffer.from(JSON.stringify({ columns: act.resize[0], rows: act.resize[1] }))))
}
for (let i = 0; ended === undefined && i < 150; i++) await sleep(0.1)
const keep = ['tty ', 'paste ', 'utf8 ', 'lines ', 'winch ', 'int ', 'tstp ', 'line ', 'eof ', 'ready-', 'read ended', 'MISSING']
for (const line of out.replaceAll('\r', '').split('\n')) {
  const found = keep.map((k) => line.indexOf(k)).filter((i) => i >= 0)
  if (found.length > 0 && !line.includes(' of the paste')) console.log(line.slice(Math.min(...found)))
}
console.log('status', ended === undefined ? 'running' : ended.signal !== null ? `signal ${constants.signals[ended.signal]}` : `exit ${ended.code}`)
socket.destroy()
