// Page side of scripts/simulate.py: runs the firmware worker and carries out commands from the local server.
const zh = navigator.language.startsWith('zh')
const words = {
  key: ['Side key', '侧键'], restart: ['Restart', '重新启动'], save: ['Save screenshot', '保存截图'], sound: ['Sound', '声音'],
  roll: ['Tilt sideways', '左右倾斜'], pitch: ['Tilt forward', '前后倾斜'], log: ['Firmware log', '固件日志'],
  note: ['Runs only on this computer. Touch feel, radio, power and speed still need a real badge.', '只在本机运行。触摸手感、无线、供电和真实速度仍需在徽章上测试。'],
  idle: ['Waiting for a build', '等待构建'], loading: ['Starting', '正在启动'], running: ['Running', '运行中'],
  sleeping: ['Off. Press the side key', '已关机，按侧键唤醒'], failed: ['Failed. See the log', '运行失败，请看日志'],
  replaced: ['Open in another tab', '已在另一个标签页打开'], offline: ['Local server stopped', '本地服务已停止'],
}
const word = name => words[name][Number(zh)]
document.documentElement.lang = zh ? 'zh-CN' : 'en'
for (const element of document.querySelectorAll('[data-t]')) element.textContent = word(element.dataset.t)
const $ = id => document.getElementById(id)
const canvas = $('screen'), context = canvas.getContext('2d'), picture = context.createImageData(360, 360)
const page = crypto.randomUUID()

// Browsers may freeze a background tab, which would stop the firmware. A held lock exempts the page.
void navigator.locks?.request('sugarat-simulator-' + page, () => new Promise(() => {}))

const timer = new Worker('timer.js'), sleeps = new Map()
let sleepId = 0
timer.onmessage = ({ data }) => { sleeps.get(data)(); sleeps.delete(data) }
const sleep = ms => new Promise(resolve => { sleeps.set(++sleepId, resolve); timer.postMessage({ id: sleepId, ms }) })

let run = { id: 0 }, state = 'idle', worker, alive = false, speed = .25, logs = '', logTotal = 0, launch = 0, reporting
let audio, nextSound = 0
const presses = new Map()

function show(name) { $('state').textContent = word(name) }
function report(extra = {}) {
  return fetch(`report?page=${page}`, { method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ run: run.id, state, logs, ...extra }) }).catch(() => {})
}
function enter(next) { state = next; show(next); void report() }
function log(text) {
  logs = (logs + text).slice(-16384)
  logTotal += text.length
  if (reporting) return
  reporting = sleep(200).then(() => {
    reporting = undefined
    const box = $('log'), follow = box.scrollHeight - box.scrollTop - box.clientHeight < 40
    box.textContent = logs
    if (follow) box.scrollTop = box.scrollHeight
    void report()
  })
}
function fail(message) {
  if (message) log(message + '\n')
  worker?.terminate()
  worker = undefined
  alive = false
  enter('failed')
}
const send = (message, transfer = []) => { if (alive) worker.postMessage(message, transfer) }
const text = message => send({ op: 'text', data: JSON.stringify(message) })

function draw(bytes) {
  const view = new DataView(bytes)
  if (bytes.byteLength !== 5 + 360 * 360 * 2 || view.getUint16(1, true) !== 360 || view.getUint16(3, true) !== 360) return
  const out = picture.data
  for (let from = 5, to = 0; from < bytes.byteLength; from += 2, to += 4) {
    const color = view.getUint16(from, true), r = color >> 11, g = color >> 5 & 63, b = color & 31
    out[to] = r << 3 | r >> 2; out[to + 1] = g << 2 | g >> 4; out[to + 2] = b << 3 | b >> 2; out[to + 3] = 255
  }
  context.putImageData(picture, 0, 0)
  if (state === 'loading') enter('running')
}
function play(bytes) {
  if (!audio || audio.state !== 'running' || bytes.byteLength < 7) return
  const view = new DataView(bytes), rate = view.getUint32(1, true), count = bytes.byteLength - 5 >> 1
  if (rate < 8000 || rate > 96000 || nextSound > audio.currentTime + .35) return
  const buffer = audio.createBuffer(1, count, rate), channel = buffer.getChannelData(0)
  for (let i = 0; i < count; i++) channel[i] = view.getInt16(5 + i * 2, true) / 32768
  const source = audio.createBufferSource()
  source.buffer = buffer
  source.connect(audio.destination)
  nextSound = Math.max(nextSound, audio.currentTime + .08)
  source.start(nextSound)
  nextSound += buffer.duration
}
async function read(url) {
  const response = await fetch(url)
  if (!response.ok) throw new Error(`${url}: HTTP ${response.status}`)
  return response.arrayBuffer()
}
async function boot() {
  const current = ++launch
  worker?.terminate()
  worker = undefined
  alive = false
  logs = ''
  presses.clear()
  $('log').textContent = ''
  $('roll').value = $('pitch').value = 0
  $('project').textContent = run.project
  document.title = `${run.project} · Sugarat Simulator`
  context.clearRect(0, 0, 360, 360)
  enter('loading')
  let module, segments
  try {
    [module, ...segments] = await Promise.all([read('runtime/esp32sim.wasm'),
      read('runtime/esp32s3_rev0_rom.elf').then(data => ({ kind: 0, data })),
      ...run.offsets.map(async at => ({ ...{ 0: { kind: 1 }, 32768: { kind: 2 }, 65536: { kind: 3 } }[at] ?? { at }, data: await read(`image?offset=${at}`) }))])
  } catch (error) { if (current === launch) fail(String(error)); return }
  if (current !== launch) return
  const started = worker = new Worker('runtime/worker.js', { type: 'module' })
  let remaining = segments.length
  started.onerror = event => { if (started === worker) fail(event.message) }
  started.onmessage = ({ data }) => {
    if (started !== worker) return
    if (data.log) log(data.log + '\n')
    if (data.created === false || data.ok === false || data.started === false || data.stopped) { fail(data.error); return }
    if (data.ready) started.postMessage({ op: 'create', board: 'sugarat-v1', flash_mb: 32, psram_mb: 8 })
    if (data.created) for (const image of segments) started.postMessage({ op: 'load', ...image }, [image.data])
    if (data.loaded !== undefined && --remaining === 0) started.postMessage({ op: 'start' })
    if (data.started) alive = true
    if (data.contact) { presses.get(data.contact)?.(); presses.delete(data.contact) }
    if (data.pace) speed = Math.min(1, Math.max(.05, data.pace.speed))
    if (data.text) { const message = JSON.parse(data.text); if (message.t === 'serial' && message.src === 'uart0') log(message.data) }
    if (data.bin) {
      if (new Uint8Array(data.bin, 0, 1)[0] === 2) play(data.bin)
      else draw(data.bin)
      if (data.ack) started.postMessage({ op: 'frame-ack' })
    }
    if (data.powerState) { alive = false; context.clearRect(0, 0, 360, 360); enter('sleeping') }
  }
  started.postMessage({ op: 'init', wasm: module, frameAck: true }, [module])
  await sleep(30000)
  if (current === launch && state === 'loading') fail('No display frame within 30 seconds.')
}
function key(down) {
  if (state === 'sleeping' && down) { enter('loading'); worker.postMessage({ op: 'power-on' }) }
  else text({ t: 'btn', pin: 6, v: Number(down) })
}
function tilt(roll, pitch) { $('roll').value = roll; $('pitch').value = pitch; send({ op: 'tilt', roll, pitch }) }
/** The visible round area on black, as the badge shows it. A cover is the 300x300 JPEG that publishing accepts as is. */
function screenshot(cover = false) {
  const copy = document.createElement('canvas'), target = copy.getContext('2d'), size = cover ? 300 : 360
  copy.width = copy.height = size
  target.fillRect(0, 0, size, size)
  target.arc(size / 2, size / 2, size / 2, 0, Math.PI * 2)
  target.clip()
  target.imageSmoothingQuality = 'high'
  target.drawImage(canvas, 0, 0, size, size)
  return cover ? copy.toDataURL('image/jpeg', .95) : copy.toDataURL('image/png')
}
function mark(x, y) {
  const dot = $('touch'), inset = canvas.offsetLeft
  dot.style.left = `${inset + (x + .5) / 360 * canvas.offsetWidth}px`
  dot.style.top = `${inset + (y + .5) / 360 * canvas.offsetHeight}px`
  dot.hidden = false
}

async function perform(command) {
  const current = launch, before = logTotal
  if (command.action === 'tap') {
    mark(command.x, command.y)
    const released = new Promise(resolve => presses.set(command.id, resolve))
    send({ op: 'contact', press: { id: command.id, x: command.x, y: command.y, endX: command.endX, endY: command.endY, ms: command.ms } })
    await released
    $('touch').hidden = true
  } else if (command.action === 'key') {
    key(true)
    await sleep(Math.max(55, command.ms) / speed)
    key(false)
  } else if (command.action === 'tilt') tilt(command.roll, command.pitch)
  await sleep(command.wait)
  if (current !== launch) return
  const added = logTotal - before
  void report({ answer: { id: command.id, logs: added > 0 ? logs.slice(-added) : '', ...command.shot ? { picture: screenshot(command.cover) } : {} } })
}

$('restart').onclick = () => { if (run.id) void boot() }
$('save').onclick = () => {
  const link = document.createElement('a')
  link.href = screenshot()
  link.download = `${run.project ?? 'sugarat'}.png`
  link.click()
}
$('sound').onclick = async () => {
  if (audio) { void audio.close(); audio = undefined } else { audio = new AudioContext(); nextSound = 0; await audio.resume() }
  $('sound').setAttribute('aria-pressed', String(Boolean(audio)))
}
for (const id of ['roll', 'pitch']) $(id).oninput = () => tilt(Number($('roll').value), Number($('pitch').value))
$('key').onpointerdown = event => {
  $('key').setPointerCapture(event.pointerId)
  const began = performance.now()
  key(true)
  $('key').onpointerup = $('key').onpointercancel = async () => {
    $('key').onpointerup = $('key').onpointercancel = null
    await sleep(Math.max(0, Math.min(800, 55 / speed) - (performance.now() - began)))
    key(false)
  }
}
$('key').onkeydown = event => { if (event.key === 'Enter' || event.key === ' ') { event.preventDefault(); if (!event.repeat) key(true) } }
$('key').onkeyup = event => { if (event.key === 'Enter' || event.key === ' ') { event.preventDefault(); key(false) } }
let finger
function touch(event, down, first = false) {
  const box = canvas.getBoundingClientRect(), scale = value => Math.max(0, Math.min(359, Math.floor(value * 360)))
  send({ op: 'contact', x: scale((event.clientX - box.left) / box.width), y: scale((event.clientY - box.top) / box.height), down, first })
}
canvas.onpointerdown = event => { if (finger === undefined) { finger = event.pointerId; canvas.setPointerCapture(finger); touch(event, true, true) } }
canvas.onpointermove = event => { if (event.pointerId === finger) touch(event, true) }
canvas.onpointerup = canvas.onpointercancel = event => { if (event.pointerId === finger) { finger = undefined; touch(event, false) } }

show('idle')
let hello = '&hello=1', failures = 0
for (;;) {
  let next
  try {
    next = await (await fetch(`next?page=${page}&run=${run.id}${hello}`)).json()
    failures = 0
  } catch {
    if (++failures === 5) { show('offline'); break }
    await sleep(1000)
    continue
  }
  hello = ''
  if (next.replaced) { launch++; worker?.terminate(); worker = undefined; alive = false; show('replaced'); break }
  if (next.run) { run = next.run; void boot() }
  // Commands arrive one at a time per caller, and overlapping callers keep their order.
  for (const command of next.commands ?? []) await perform(command)
}
