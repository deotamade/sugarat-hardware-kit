/** Offline image check and explicitly confirmed USB deployment into the Sugarat launcher Apps area. */
import { execFileSync } from 'node:child_process'
import { existsSync, readdirSync, readFileSync } from 'node:fs'
import { homedir } from 'node:os'
import { dirname, join } from 'node:path'
import { parseArgs } from 'node:util'
import { installLocalPlay, validateApplication } from './local-play.mjs'

const usage = `Check a build:   node apps.mjs --bin BUILD/PROJECT.bin
Preview a slot:  node apps.mjs --bin BUILD/PROJECT.bin --port PORT --allow-reset
Install:         node apps.mjs --bin BUILD/PROJECT.bin --port PORT --allow-reset --accept-plan PLAN_ID
--python PATH    Python that can run esptool. Found automatically from ESP-IDF when omitted.`

/** Report a stop as JSON: nothing was written unless the installer says otherwise. */
function stop(reason, message, nextAction) {
  console.log(JSON.stringify({ status: 'launcher_blocked', write: 'not_started', reason, message, nextAction }, null, 2))
  process.exit(1)
}

/** Text of a failed child process, without the Node stack. */
const failure = error => [error.stderr, error.stdout].map(text => String(text ?? '').trim()).filter(Boolean).join('\n').slice(-1200) || error.message

/** Candidate interpreters: the active ESP-IDF environment, PATH, then installed ESP-IDF environments, newest first. */
function pythons() {
  const inside = root => join(root, ...process.platform === 'win32' ? ['Scripts', 'python.exe'] : ['bin', 'python'])
  const root = join(process.env.IDF_TOOLS_PATH ?? join(homedir(), '.espressif'), 'python_env')
  const installed = existsSync(root) ? readdirSync(root).sort((a, b) => b.localeCompare(a, 'en', { numeric: true })).map(name => inside(join(root, name))) : []
  return [...process.env.IDF_PYTHON_ENV_PATH ? [inside(process.env.IDF_PYTHON_ENV_PATH)] : [], 'python3', 'python', ...installed]
}

const { values } = parseArgs({ options: {
  bin: { type: 'string' }, port: { type: 'string' }, python: { type: 'string' }, help: { type: 'boolean' },
  'allow-reset': { type: 'boolean' }, 'accept-plan': { type: 'string' },
} })
if (values.help) {
  console.log(usage)
  process.exit(0)
}
const file = values.bin
if (!file || !file.endsWith('.bin')) throw new Error('Use --bin BUILD/PROJECT.bin\n' + usage)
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
  throw new Error('Use the original play build with its 32-bit flash mapping settings')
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
  const execute = (python, args) => execFileSync(python, ['-I', '-m', 'esptool', ...args],
    { timeout: 180000, encoding: 'utf8', stdio: 'pipe', env: { ...process.env, NO_COLOR: '1' } })
  let python, version
  const attempts = []
  for (const candidate of values.python ? [values.python] : pythons()) {
    try {
      version = execute(candidate, ['version'])
      python = candidate
      break
    } catch (error) { attempts.push(`${candidate}: ${failure(error).split('\n').at(-1)}`) }
  }
  if (!python) stop('esptool_missing', attempts.join('\n'),
    'The badge was not accessed. Activate ESP-IDF or pass --python with the Python of its environment, which can import esptool, then run the same command again.')
  const tool = (...args) => execute(python, args)
  const legacy = /^(?:esptool\.py v)?4\./m.test(version)
  function run(args) {
    const native = args.map((arg, i) => legacy && (i === 1 || i === 2) ? arg.replaceAll('-', '_') : arg)
    return tool('--chip', 'esp32s3', '--port', values.port, '--baud', '460800', ...native)
  }
  let info
  try { info = run(['--after', 'hard-reset', 'flash-id']) }
  catch (error) {
    stop('badge_unreachable', failure(error),
      'Nothing was written. Check the USB data cable, that the badge is on, that --port is the 303A:1001 device, that no other program holds the port and that the sandbox allows serial access.')
  }
  const mac = /^MAC:\s*([a-f\d:]+)/im.exec(info)?.[1]
  if (!mac || !/^(?:Chip type:|Chip is)\s*ESP32-S3\b/im.test(info) || !/^Detected flash size:\s*32\s*MB\s*$/im.test(info))
    stop('badge_mismatch', 'Expected an identified 32 MiB ESP32-S3 device.', 'Nothing was written. Ask the user which port is the Sugarat badge.')
  const result = await installLocalPlay(image, mac, plan, async args => {
    try { run(args) } catch (error) { throw new Error(`Launcher operation failed: ${args[2]}\n${failure(error)}`) }
  })
  console.log(JSON.stringify(result, null, 2))
  if (result.status !== (plan ? 'launcher_installed' : 'launcher_preview')) process.exitCode = 1
}
