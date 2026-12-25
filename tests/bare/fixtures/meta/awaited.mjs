export const url = import.meta.url
export const nested = (await import('./deeper.mjs'), import.meta.filename)
