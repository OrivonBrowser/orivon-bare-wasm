// What the gathering of licences must refuse. Run: node --test tests/notices.test.mjs
import assert from 'node:assert/strict'
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { dirname, join } from 'node:path'
import { test } from 'node:test'
import { gatherNotices } from '../packaging/notices.mjs'

const MIT = 'Permission is hereby granted, free of charge, to any person obtaining a copy of this software.'
const commit = 'a'.repeat(40)
const WASM = Buffer.from('/node_modules/leaf/package.json /node_modules/leaf/index.js')

/** Gathers from a small tree of one library, one add-on and one bundled package, with `files` written over it (null removes one). */
function gather (files = {}, { wasm = WASM, linked = ['bare-x@1.0.0'] } = {}) {
  const root = mkdtempSync(join(tmpdir(), 'notices-'))
  const dep = { repo: 'o/r', ref: 'v1', commit }
  const tree = {
    'deps.json': JSON.stringify({ libraries: { 'bare-sidecar': dep }, addons: { 'bare-x': dep } }),
    'packaging/parts.json': JSON.stringify({ notLinked: {}, toolchain: [], leftOut: {}, takenUnderApache: [] }),
    'libc/orivon/.keep': '',
    'src/bare-sidecar/LICENSE': MIT,
    'src/bare-sidecar/.git/pinned': commit,
    'src/bare-x/LICENSE': MIT,
    'src/bare-x/.git/pinned': commit,
    'src/bare-x/package.json': '{"version":"1.0.0"}',
    'src/node_modules/leaf/LICENSE': MIT,
    'src/node_modules/leaf/package.json': '{"name":"leaf","version":"2.0.0","license":"MIT"}',
    ...files
  }
  try {
    for (const [path, text] of Object.entries(tree)) {
      if (text === null) continue
      mkdirSync(dirname(join(root, path)), { recursive: true })
      writeFileSync(join(root, path), text)
    }
    return gatherNotices({ root, src: join(root, 'src'), wasm, linked })
  } finally {
    rmSync(root, { recursive: true, force: true })
  }
}

test('a tree whose every part has a licence gives the notices', () => {
  const { text, counts } = gather({ 'src/bare-x/NOTICE': 'Copyright the X authors' })
  assert.deepEqual([counts.libraries, counts.addons, counts.packages, counts.texts], [1, 1, 1, 1])
  assert.match(text, /## add-on bare-x@1\.0\.0/)
  assert.match(text, /Copyright the X authors/)
})

const PUBLIC = {
  'deps.json': JSON.stringify({ libraries: { 'bare-sidecar': { repo: 'o/r', ref: 'v1', commit }, free: { url: 'https://a.example/free.zip', ref: '1', sha256: 'c'.repeat(64) } }, addons: { 'bare-x': { repo: 'o/r', ref: 'v1', commit } } }),
  'packaging/parts.json': JSON.stringify({ notLinked: {}, toolchain: [], leftOut: {}, takenUnderApache: [], publicDomain: { free: { file: 'free.h', says: 'disclaims copyright' } } }),
  'src/free/.git/pinned': 'c'.repeat(64),
  'src/free/free.h': '/* a file */\n/*\n** The author disclaims copyright to it.\n**    May you share freely.\n*/\n'
}

test('a source in the public domain is named with what it says, and its archive', () => {
  const { text } = gather(PUBLIC)
  assert.match(text, /## free\n\nSource: https:\/\/a\.example\/free\.zip \(1\), SHA-256 c{64}\nLicences: public domain/)
  assert.match(text, /The author disclaims copyright to it\.\n +May you share freely\./)
})

for (const [what, files, said, options] of [
  ['a library with no licence text', { 'src/bare-sidecar/LICENSE': null }, /bare-sidecar: no licence text/],
  ['an add-on under the GPL', { 'src/bare-x/LICENSE': 'GNU GENERAL PUBLIC LICENSE\n  Version 2, June 1991' }, /may not ship/],
  ['a licence text nobody knows', { 'src/bare-x/LICENSE': 'All rights reserved. Ask first.' }, /does not know/],
  ['a source under the LGPL', { 'src/bare-x/a.c': '/* Copyright 2001 A. This library is free software under the terms of the GNU Lesser General Public License. */' }, /a\.c is under/],
  ['a source that names another licence', { 'src/bare-x/a.c': '// SPDX-License-Identifier: GPL-2.0-only\n' }, /GPL-2\.0-only/],
  ['a bundled package that is not installed', { 'src/node_modules/leaf/package.json': null }, /leaf is bundled .* not installed/],
  ['a bundled package with no licence text', { 'src/node_modules/leaf/LICENSE': null }, /leaf: no licence text/],
  ['files of a package no package.json names', {}, /holds files of ghost/, { wasm: Buffer.concat([WASM, Buffer.from(' /node_modules/ghost/x.js')]) }],
  ['sources at another commit', { 'src/bare-x/.git/pinned': 'b'.repeat(40) }, /not at a{40}/],
  ['a source that no longer says it is in the public domain', { ...PUBLIC, 'src/free/free.h': '/* a file */' }, /free\.h no longer says/],
  ['an archive with another hash', { ...PUBLIC, 'src/free/.git/pinned': 'd'.repeat(64) }, /not at c{64}/],
  ['an add-on at another version than the linked one', {}, /is at 1\.0\.0/, { linked: ['bare-x@1.1.0'] }],
  ['an add-on deps.json does not have', {}, /deps\.json does not have it/, { linked: ['bare-y@1.0.0'] }]
]) {
  test(`it stops at ${what}`, () => assert.throws(() => gather(files, options), said))
}
