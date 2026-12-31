// index.html gives the same file as tools/qr2sd.py, with the codes in any order, and nothing with a wrong one: node tests/test_page.mjs codes.txt
import assert from 'node:assert'
import { execFileSync } from 'node:child_process'
import { mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import vm from 'node:vm'

const [, check, data] = readFileSync(process.argv[2], 'utf8').match(/(?:TENCHU |#)1\/1[ /]([0-9A-F]{8})[ /]([0-9A-V]+)/)
const folder = mkdtempSync(join(tmpdir(), 'page-'))
const convert = text => {
  writeFileSync(join(folder, 'codes'), text)
  execFileSync('python3', ['tools/qr2sd.py', join(folder, 'codes'), join(folder, 'out')])
  const [name] = readdirSync(join(folder, 'out'))
  return { name, bytes: readFileSync(join(folder, 'out', name)) }
}
const page = () => {
  const things = {}, store = {}
  const document = { documentElement: {}, getElementById: id => things[id] ??= { addEventListener() {} } }
  const context = vm.createContext({ document, navigator: { language: 'es-AR' }, location: { hash: '' }, addEventListener() {}, TextDecoder, TextEncoder,
    localStorage: { getItem: key => store[key] ?? null, setItem: (key, value) => { store[key] = value }, removeItem: key => { delete store[key] } } })
  vm.runInContext(readFileSync('index.html', 'utf8').match(/<script>([^]*)<\/script>/)[1], context)
  return { things, read: text => { context.text = text; return vm.runInContext('read(text); file', context) } }
}
const same = file => {
  assert.equal(file.name, good.name)
  assert.deepEqual(Buffer.from(file.bytes), good.bytes)
}

const good = convert(`TENCHU 1/1 ${check} ${data}`)
same(page().read(`#1/1/${check}/${data}`))
same(page().read(`TENCHU 1/1 ${check} ${data}`))
const third = Math.floor(data.length / 3), pieces = [data.slice(0, third), data.slice(third, 2 * third), data.slice(2 * third)], several = page()
assert.equal(several.read(`#3/3/${check}/${pieces[2]}`), null)
assert.match(several.things.about.textContent, /1 de 3.*1, 2/)
assert.equal(several.read(`#1/3/${check}/${pieces[0]}`), null)
same(several.read(`#2/3/${check}/${pieces[1]}`))
same(convert(pieces.map((piece, i) => `https://example.org/#${i + 1}/3/${check}/${piece}`).join('\n')))
assert.equal(page().read(`#1/1/${check}/${data.replace(/.$/, last => last === '0' ? 'V' : '0').replace(/^./, first => first === '0' ? '1' : '0')}`), null)
for (const bad of ['', '#', '#1/1', '#0/0/00000000/0', '#2/1/00000000/0', `#1/1/811C9DC5/0`]) assert.equal(page().read(bad), null)
rmSync(folder, { recursive: true })
console.log('page:', good.name, good.bytes.length, 'bytes, as qr2sd.py;', several.things.title.textContent, '|', several.things.about.textContent)
