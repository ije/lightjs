// The compression of names in the Intl data. A context-mixing model predicts
// each bit from the text so far, and an arithmetic coder stores what is left.
// intl_currency.inc has the same model.
import assert from 'node:assert/strict'

// Counts and probabilities of the model. A cell has a 22-bit probability above
// a 10-bit count. Mixing works on logistic values of 12 bits.
const INPUTS = 8, CELLS = 1 << 20, LIMIT = 12, RECENT = 4096
export const curve = [1, 2, 3, 6, 10, 16, 27, 45, 73, 120, 194, 310, 488, 747, 1101, 1546, 2047, 2549, 2994, 3348, 3607, 3785, 3901, 3975, 4022, 4050, 4068, 4079, 4085, 4089, 4092, 4093, 4095]
export const rates = Array.from({ length: LIMIT + 1 }, (_, n) => Math.floor(5 * 65536 / (5 * n + 6)))
function squash(x) {
  x = Math.max(-2048, Math.min(2047, x))
  const at = (x >> 7) + 16, part = x & 127
  return curve[at] * (128 - part) + curve[at + 1] * part + 64 >> 7
}
const stretch = new Int16Array(4096).fill(2047)
for (let x = -2047, p = 0; x <= 2047; x++) while (p <= squash(x)) stretch[p++] = x

export class Model {
  constructor(from) {
    this.cells = from?.cells.slice() ?? new Uint32Array(CELLS).fill(0x80000000)
    this.weights = from?.weights.slice() ?? new Int32Array((256 + 4) * INPUTS).fill(20000)
    this.recent = from?.recent.slice() ?? new Uint32Array(RECENT)
    this.text = from?.text.slice() ?? Array(8).fill(0)
    this.starts = from?.last ?? []
    this.alphabet = from?.alphabet ?? Array(128).fill('')
    this.last = []
  }
  code(block) {
    const { cells, weights, recent, text, starts, last } = this
    const out = [], bases = new Uint32Array(INPUTS), x = new Int32Array(INPUTS), at = new Uint32Array(INPUTS)
    // ALIGNED is the same place in the last form or in the line of the parent,
    // MATCH what followed the last four bytes before.
    let aligned = 0, match = 0, length = 0, start = text.length, form = 0, word = 0, low = 0, high = 0xffffffff
    const separator = c => c === 10 || c === 126 || c === 9
    last.push(start)
    for (const byte of block) {
      const n = text.length, near = aligned && text[aligned], next = aligned && (text[aligned + 1] ?? 0)
      const guess = match && text[match], c1 = text[n - 1], c2 = text[n - 2], c3 = text[n - 3]
      const contexts = [c2 | c1 << 8, c3 | c2 << 8 | c1 << 16, near | next << 8 | c1 << 16, word,
        guess | (length > 3) << 8, near | c1 << 8 | form << 16, c1, near]
      contexts.forEach((c, i) => { bases[i] = Math.imul(c + Math.imul(i, 0x2F0B4C47), 0x9E3779B1) >>> 12 })
      const place = (256 + (form > 0) + 2 * (match > 0)) * INPUTS
      for (let k = 7, seen = 1; k >= 0; k--) {
        let sum = 0
        const row = seen * INPUTS
        for (let i = 0; i < INPUTS; i++) {
          at[i] = bases[i] + seen * 0x9E35 & CELLS - 1
          x[i] = stretch[cells[at[i]] >>> 20]
          sum += x[i] * (weights[place + i] + weights[row + i])
        }
        const p = squash(Math.floor(sum / 131072)), bit = byte >> k & 1
        // Without room for both bits, the decoder reads garbage and can hang.
        assert(p > 0 && p < 4096 && low < high)
        const middle = low + Math.floor((high - low) / 4096) * p
        if (bit) high = middle
        else low = middle + 1
        while (!((low ^ high) >>> 24)) {
          out.push(high >>> 24)
          low = low << 8 >>> 0
          high = (high << 8 | 255) >>> 0
        }
        const error = (bit << 12) - p
        for (let i = 0; i < INPUTS; i++) {
          const change = x[i] * error + 1024 >> 11, cell = cells[at[i]], count = cell & 1023, old = cell >>> 10
          weights[place + i] += change
          weights[row + i] += change
          const now = old + Math.floor(((bit ? 0x3fffff : 0) - old) * rates[count] / 65536)
          cells[at[i]] = (now * 1024 + Math.min(count + 1, LIMIT)) >>> 0
        }
        seen = seen * 2 + bit
      }
      text.push(byte)
      if (match && text[match] === byte) {
        match++
        length++
      } else match = length = 0
      const key = Math.imul(text[n - 3] | text[n - 2] << 8 | text[n - 1] << 16 | byte << 24, 0x9E3779B1) >>> 20
      if (!match && recent[key]) {
        match = recent[key]
        while (length < 15 && text[n - length] && text[match - 1 - length] === text[n - length]) length++
        if (length < 3) match = length = 0
      }
      recent[key] = n + 1
      if (byte === 10) {
        start = n + 1
        last.push(start)
        aligned = starts[last.length - 1] ?? 0
        form = word = 0
      } else if (separator(byte)) {
        aligned = start
        start = n + 1
        form++
        word = 0
      } else if (byte === 32) {
        word = 0
        while (text[aligned] > 32 && text[aligned] !== 126) aligned++
        if (text[aligned] === 32) aligned++
      } else {
        word = Math.imul(word + byte + 1, 0x2F0B4C47) >>> 0
        if (text[aligned] > 32 && text[aligned] !== 126) aligned++
      }
    }
    // Any bytes can follow the last ones.
    for (let bits = 24; ; bits -= 8) {
      const end = Math.floor(low / 2 ** bits) + 1
      if ((end + 1) * 2 ** bits - 1 > high) continue
      for (let n = 24; n >= bits; n -= 8) out.push(Math.floor(end / 2 ** (n - bits)) & 255)
      break
    }
    return Buffer.from(out)
  }
}

// A character outside ASCII takes the byte of its low 7 bits, or the next one
// that the block has not declared, so that related scripts look alike. The block
// declares those that its parent does not have or that lose their byte.
export function encode(lines, alphabet) {
  const text = lines.join('\n') + '\n\0'
  const used = [...new Set(text)].filter(c => c > '\x7f').sort()
  if (alphabet.utf8 || used.length > 128) {
    return { table: Object.assign([], { utf8: true }), bytes: Buffer.concat([Buffer.from([255, 10]), Buffer.from(text)]) }
  }
  let declared = [], table
  for (let missing = used.filter(c => !alphabet.includes(c)); ; missing = used.filter(c => !table.includes(c))) {
    declared = [...declared, ...missing].sort()
    table = [...alphabet]
    const taken = new Set()
    for (const c of declared) {
      let at = c.charCodeAt() & 127
      while (taken.has(at)) at = at + 1 & 127
      taken.add(at)
      table[at] = c
    }
    if (used.every(c => table.includes(c))) break
  }
  return { table, bytes: Buffer.concat([Buffer.from(declared.join('') + '\n'),
    Buffer.from(Array.from(text, c => c > '\x7f' ? 128 + table.indexOf(c) : c.charCodeAt()))]) }
}
