import { url } from './inner.mjs'
export default [import.meta.url, url].map((url) => url.split('/').pop()).join()
