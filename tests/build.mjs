import { join } from 'node:path'

const cpu = ['x64', 'x86_64'].includes(process.env.ARCH || process.arch) ? 'x64' : 'arm64'
export const intl = !process.env.NO_INTL
export const build = join(import.meta.dirname, '..', 'build')
export const output = join(build, cpu + (intl ? '' : '-no-intl') + (process.env.CHECK ? '-check' : ''))
