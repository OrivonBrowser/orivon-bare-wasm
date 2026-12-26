// @ts-check
// orivon-bare-wasm's plugin over the program beside this file, which holds PearTube's native add-ons too. The links are
// those PearTube's `postinstall` makes, which npm takes out when a package is added.
import { createPlugin } from 'orivon-bare-wasm/plugin'

export default createPlugin({ name: 'orivon-bare-peartube', program: new URL('.', import.meta.url), links: { events: 'bare-events', dgram: 'bare-dgram', os: 'bare-os', buffer: 'bare-buffer' } })
