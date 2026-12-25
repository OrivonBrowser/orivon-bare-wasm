// @ts-check
// What a plugin says of a file of the project.

export const problem = (file, what) => ({ level: /** @type {const} */ ('problem'), file, what })
export const warning = (file, what) => ({ level: /** @type {const} */ ('warning'), file, what })
export const hint = (file, what) => ({ level: /** @type {const} */ ('hint'), file, what })
export const isFields = (value) => typeof value === 'object' && value !== null && !Array.isArray(value)
