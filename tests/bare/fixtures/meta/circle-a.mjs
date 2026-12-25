import { fromB } from './circle-b.mjs'
export function whereA () { return import.meta.url }
export const seen = [...fromB, whereA()]
