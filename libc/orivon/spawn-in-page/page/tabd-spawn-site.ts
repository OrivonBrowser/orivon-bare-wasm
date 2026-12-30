// The site the spawn cases run in. Apart from the specs: one that took it from another would run that one's test too.
import { fileURLToPath } from 'node:url'
import { serveApp } from './pinned-app.js'
import esbuild from 'esbuild'
import { mkdtempSync, readdirSync, readFileSync, statSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { gunzipSync, gzipSync } from 'node:zlib'
import { shimAssets } from 'orivon-shim'
import { shimEsbuildPlugin } from 'orivon-shim/tests/support/shim-esbuild-plugin.js'

export const ORIGIN = 'https://spawn-in-page.orivon.test'

/** The files the inPage cases ask the site for. */
function siteData (kid: Uint8Array): Record<string, Uint8Array> {
  const text = (s: string): Uint8Array => new TextEncoder().encode(s)
  const hello = text('hello from a file\n')
  const blob = new Uint8Array(3 * 1024 * 1024 + 17)
  for (let i = 0; i < blob.length; i++) blob[i] = (i * 7 + (i >> 11)) & 255
  const arch = text('first #!/bin/sh')
  const half = kid.length >> 1
  const files: Record<string, Uint8Array> = {
    '/d/hello.txt': hello, '/d/hello.gzc': gzipSync(hello), '/d/prog.sh': text('#!/bin/sh\necho ran\n'), '/d/blob.bin': blob,
    '/d/pack': text('first second'), '/d/arch': arch, '/d/arch.gzc': gzipSync(arch),
    '/d/kid.part0': kid.subarray(0, half), '/d/kid.part1': kid.subarray(half), '/d/kid.gzc': gzipSync(kid), '/d/plain-kid': kid,
    '/d/prog.mytool': text('#!/usr/bin/env mytool\n'),
    '/d/fresh0': kid.subarray(0, half + 1), '/d/fresh1': kid.subarray(half + 1)
  }
  for (let i = 0; i * (1 << 20) < blob.length; i++) files[`/d/blob.${i}`] = blob.subarray(i * (1 << 20), (i + 1) * (1 << 20))
  return files
}

export async function serveSite (app: Parameters<typeof serveApp>[0]): Promise<void> {
    // Written to disk, since the plugin writes the files a synchronous child needs beside the bundle.
    const out = mkdtempSync(join(tmpdir(), 'spawn-in-page-'))
    await esbuild.build({ entryPoints: [fileURLToPath(new URL('./tabd-spawn-page.ts', import.meta.url))], bundle: true, platform: 'browser', format: 'iife', target: 'es2022', outfile: join(out, 'app.js'), absWorkingDir: fileURLToPath(new URL('../../', import.meta.url)), plugins: [shimEsbuildPlugin()], logLevel: 'silent' })
    const files: Record<string, Uint8Array> = {
      ...Object.fromEntries(shimAssets().map((one) => [`/${one.name}`, new Uint8Array(readFileSync(one.path))])),
      ...Object.fromEntries(readdirSync(out, { recursive: true, encoding: 'utf8' }).filter((name) => statSync(join(out, name)).isFile()).map((name) => [`/${name}`, new Uint8Array(readFileSync(join(out, name)))])),
      '/kid.wasm': new Uint8Array(readFileSync(process.env['SPAWN_IN_PAGE_KID'] as string)),
      // A shell that is a program, for what only a family of programs shows: the shim's own is one program in the page.
      '/dash.wasm': new Uint8Array(gunzipSync(readFileSync(fileURLToPath(new URL('../../node_modules/orivon-shim/src/shim/wasix/programs/dash.wasm.gz', import.meta.url))))),
      ...siteData(new Uint8Array(readFileSync(process.env['SPAWN_IN_PAGE_KID'] as string))),
      '/index.html': new TextEncoder().encode('<!doctype html><html><head><title>spawn in page</title><script src="/app.js"></script></head><body></body></html>')
    }
    await serveApp(app, ORIGIN, { orivonApiVersion: 0, id: 'app.orivon.spawn-in-page', name: 'spawn in page', version: '1.0.0', entry: 'index.html', assets: Object.keys(files).map((path) => path.slice(1)).filter((path) => path !== 'index.html'), crossOriginIsolated: true, capabilities: { fs: { quotaBytes: 4 * 1024 ** 3 } } }, 'fs', files, [], [])
}
