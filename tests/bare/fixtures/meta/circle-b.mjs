// Runs before the module that imports it, and asks that one where it is.
import { whereA } from './circle-a.mjs'
export const fromB = [whereA(), import.meta.url]
