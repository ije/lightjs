import { execFileSync } from 'node:child_process'
import { closeSync, openSync, unlinkSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { dirname, join } from 'node:path'

export const [runner, ...names] = process.argv.slice(2)
// The Test262 build has agents.
export const agents = join(dirname(runner), 'test262')

export function exec(args, input = '', { file = runner, env, timeout = 15000 } = {}) {
  // On macOS, Node sometimes never ends a piped input above 64 KB. Use a file.
  const path = `${tmpdir()}/lightjs-fuzz-${process.pid}`
  writeFileSync(path, input)
  const stdin = openSync(path)
  unlinkSync(path)
  try {
    return execFileSync(file, args, {
      stdio: [stdin, 'pipe', 'pipe'], encoding: 'utf8', timeout, env: { ...process.env, ...env }
    })
  } finally {
    closeSync(stdin)
  }
}

export const run = input => exec([], input).trim()
