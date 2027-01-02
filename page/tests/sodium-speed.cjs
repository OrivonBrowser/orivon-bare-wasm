// sodium-speed.cjs <folder of sodium-native>: microseconds of the calls a peer makes most.
'use strict'
const s = require(process.argv[2])
const time = (what, times, call) => {
  for (let i = 0; i < times / 4; i++) call()
  const start = process.hrtime.bigint()
  for (let i = 0; i < times; i++) call()
  console.log(`${what.padEnd(34)} ${(Number(process.hrtime.bigint() - start) / 1000 / times).toFixed(2).padStart(9)} us`)
}
const pk = Buffer.alloc(32), sk = Buffer.alloc(64), message = Buffer.alloc(64, 1), signature = Buffer.alloc(64), hash = Buffer.alloc(32)
s.crypto_sign_keypair(pk, sk)
time('sign', 2000, () => s.crypto_sign_detached(signature, message, sk))
time('verify', 2000, () => s.crypto_sign_verify_detached(signature, message, pk))
const cpk = Buffer.alloc(32), csk = Buffer.alloc(32)
s.crypto_sign_ed25519_pk_to_curve25519(cpk, pk); s.crypto_sign_ed25519_sk_to_curve25519(csk, sk)
time('scalarmult', 2000, () => s.crypto_scalarmult(hash, csk, cpk))
time('generichash of 64 B', 20000, () => s.crypto_generichash(hash, message))
const large = Buffer.alloc(65536, 2)
time('generichash of 64 KB', 1000, () => s.crypto_generichash(hash, large))
const P = 'crypto_secretstream_xchacha20poly1305'
const key = Buffer.alloc(s[`${P}_KEYBYTES`], 3), state = Buffer.alloc(s[`${P}_STATEBYTES`]), header = Buffer.alloc(s[`${P}_HEADERBYTES`]), sealed = Buffer.alloc(65536 + s[`${P}_ABYTES`])
s[`${P}_init_push`](state, header, key)
time('secretstream push of 64 KB', 1000, () => s[`${P}_push`](state, sealed, large, null, 0))
const small = Buffer.alloc(1024), sealedSmall = Buffer.alloc(1024 + s[`${P}_ABYTES`])
time('secretstream push of 1 KB', 10000, () => s[`${P}_push`](state, sealedSmall, small, null, 0))
