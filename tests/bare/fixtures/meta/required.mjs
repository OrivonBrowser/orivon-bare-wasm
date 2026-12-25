import { where } from './lazy.mjs'
export const url = import.meta.url + ' ' + where().split('/').pop()
