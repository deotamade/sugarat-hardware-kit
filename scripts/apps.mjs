/** Offline image check and explicitly confirmed USB deployment for Sugarat V3. */
import { execFileSync } from 'node:child_process'
import { readFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { parseArgs } from 'node:util'
import { installLocalPlay, validateApplication } from './local-play.mjs'

const { values } = parseArgs({ options: {
  bin: { type: 'string' }, port: { type: 'string' }, python: { type: 'string', default: 'python3' },
  'allow-reset': { type: 'boolean' }, 'accept-plan': { type: 'string' },
} })
const file = values.bin
if (!file || !file.endsWith('.bin')) throw new Error('Use --bin BUILD/PROJECT.bin')
const plan = values['accept-plan']
if (plan !== undefined && !/^[a-f0-9]{64}$/.test(plan)) throw new Error('Pass the complete approved plan ID')
const dir = dirname(file)
const image = readFileSync(file)
const config = JSON.parse(readFileSync(join(dir, 'config/sdkconfig.json'), 'utf8'))
const { project } = validateApplication(image)
if (!/^[a-zA-Z0-9_.-]{1,32}$/.test(project) || project === 'SDGOODS_LAUNCHER' ||
    image[0] !== 0xe9 || image.readUInt16LE(12) !== 9 || image.readUInt32LE(32) !== 0xabcd5432 ||
    !image.includes('sc_boot\0') || !image.includes('SDGOODS_LAUNCHER\0') ||
    config.IDF_TARGET !== 'esp32s3' || !(config.BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH || config.SPI_FLASH_QUAD_32BIT_ADDR_ENABLE))
  throw new Error('Use the original V3 play build with its 32-bit flash mapping settings')
const map = readFileSync(join(dir, project + '.map'), 'utf8')
for (const symbol of ['sdgoods_device_is_managed_app', 'sdgoods_return_to_launcher', 'sdgoods_cc_open']) {
  if (!new RegExp('^' + symbol + '\\s+[^\\n]*libsdgoods_launcher\\.a', 'm').test(map))
    throw new Error('Missing launcher integration in link map')
}
if (!values.port && !plan && !values['allow-reset']) {
  console.log(JSON.stringify({ status: 'build_checked', project, bytes: image.length, deviceAccess: false }))
} else {
  if (!values['allow-reset'] || !values.port || values.port.startsWith('-'))
    throw new Error('Explicit --port and --allow-reset are required for device access')
  const tool = (...args) => execFileSync(values.python, ['-I', '-m', 'esptool', ...args],
    { timeout: 180000, encoding: 'utf8', env: { ...process.env, NO_COLOR: '1' } })
  const legacy = /^(?:esptool\.py v)?4\./m.test(tool('version'))
  function run(args) {
    const native = args.map((arg, i) => legacy && (i === 1 || i === 2) ? arg.replaceAll('-', '_') : arg)
    return tool('--chip', 'esp32s3', '--port', values.port, '--baud', '460800', ...native)
  }
  const info = run(['--after', 'hard-reset', 'flash-id'])
  const mac = /^MAC:\s*([a-f\d:]+)/im.exec(info)?.[1]
  if (!mac || !/^(?:Chip type:|Chip is)\s*ESP32-S3\b/im.test(info) || !/^Detected flash size:\s*32\s*MB\s*$/im.test(info))
    throw new Error('Expected an identified 32 MiB ESP32-S3 device')
  const result = await installLocalPlay(image, mac, plan, async args => { run(args) })
  console.log(JSON.stringify(result, null, 2))
  if (result.status !== (plan ? 'launcher_installed' : 'launcher_preview')) process.exitCode = 1
}
