import './deeper.mjs'
export const { url, dirname, filename } = import.meta
export const own = import.meta.main === false && import.meta.resolve('./lazy.mjs') === new URL('./lazy.mjs', import.meta.url).href
const first = import.meta
export const later = () => import.meta.url
later.meta = () => import.meta
export const again = () => import.meta === first
