// @ts-check
// The packs that are known: packages that bring a program with more add-ons linked into it than this one's. A warning about
// an add-on the program lacks names the pack that holds it.

export const PACKS = {
  'orivon-bare-peartube': ['peartube-ubit-bare', 'peartube-soulseek-bare', 'peartube-torrent-bare']
}

/** The pack that holds the add-on package `addon` and is not `own`, or undefined. */
export const packFor = (addon, own) => Object.entries(PACKS).find(([pack, held]) => pack !== own && held.includes(addon))?.[0]
