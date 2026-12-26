// torrent-host.mjs <swarm module> <folder> <command...>: serves a local swarm (a tracker and a seeder) with one file, a peer that never
// answers and a port that closes the swarm, writes what torrent-app.js needs into <folder>, runs the command and ends with its status.
import { spawn } from 'node:child_process'
import { writeFileSync } from 'node:fs'
import { createServer } from 'node:net'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'

const [module, folder, ...command] = process.argv.slice(2)
const { createLocalSwarm, buildSyntheticMkv } = await import(pathToFileURL(module))
const swarm = await createLocalSwarm({ pieceLength: 32768 })
const data = buildSyntheticMkv(8 * 1024 * 1024, 66)
const fixture = swarm.addTorrentFixture({ name: 'Film.2024.1080p', files: [{ path: 'Film.2024.1080p.mkv', data }] })
const listen = (handler) => new Promise((resolve) => { const server = createServer(handler); server.listen(0, '127.0.0.1', () => resolve(server.address().port)) })
const held = new Set()
const silent = await listen((socket) => { held.add(socket); socket.on('error', () => {}) })
const control = await listen((socket) => socket.once('data', async () => { await swarm.close(); socket.end('closed') }))
writeFileSync(join(folder, 'film.bin'), data)
writeFileSync(join(folder, 'config.json'), JSON.stringify({ magnet: fixture.magnet, control, stall: `magnet:?xt=urn:btih:${'a'.repeat(40)}&x.pe=127.0.0.1:${silent}` }))
const run = spawn(command[0], command.slice(1), { stdio: 'inherit' })
const timer = setTimeout(() => run.kill('SIGKILL'), 120_000)
run.on('exit', (status) => { clearTimeout(timer); process.exit(status ?? 124) })
