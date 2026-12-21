import assert from 'node:assert/strict';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';

const output = resolve(process.argv[2] ?? 'build/host-test');
const keys = JSON.parse(readFileSync('keys.json', 'utf8'));
const diagram = JSON.parse(readFileSync('diagram.json', 'utf8'));
const labels = new Map(diagram.parts.map(part => [part.id, part.attrs?.label]));
const WIDTH = 122;
const HEIGHT = 250;
const LOW = 0;
const HIGH = 1;
const OUTPUT_LOW = 16;
const OUTPUT_HIGH = 17;
let now = 0;
const timers = [];
const pressed = new Set();

function runFor(micros) {
  const end = now + micros;
  for (;;) {
    const pending = timers.filter(timer => timer.at <= end).sort((a, b) => a.at - b.at)[0];
    if (!pending) break;
    now = pending.at;
    pending.at = pending.repeat ? now + pending.period : Infinity;
    pending.fire();
  }
  now = end;
}

function model(path, extra = {}) {
  const memory = new WebAssembly.Memory({ initial: 16 });
  const bytes = new Uint8Array(memory.buffer);
  const data = new DataView(memory.buffer);
  const read32 = addr => data.getUint32(addr, true);
  const nameAt = pointer => Buffer.from(bytes.subarray(pointer, bytes.indexOf(0, pointer))).toString();
  const pins = [];
  const watchers = new Map();
  const screen = Buffer.alloc(WIDTH * HEIGHT * 4);
  const pin = name => pins.findIndex(p => p.name === name);
  let instance;
  let spi;
  let i2c;
  const call = (pointer, ...args) => instance.exports.__indirect_function_table.get(pointer)(...args);
  const pinRead = id => {
    const state = pins[id];
    if (state.driven !== undefined) return state.driven;
    if (state.mode === OUTPUT_LOW || state.mode === OUTPUT_HIGH || state.mode === 1) return state.value;
    if (/^C[0-8]$/.test(state.name)) {
      const col = Number(state.name[1]);
      for (const [row, column] of pressed) {
        if (column === col && pinRead(pin(`R${row}`)) === LOW) return LOW;
      }
    }
    return HIGH;
  };
  const spiFinish = () => {
    const transaction = spi.active;
    spi.active = undefined;
    if (transaction) call(spi.done, spi.user, transaction.addr, transaction.received);
  };
  const env = {
    memory,
    pinInit: (name, mode) => pins.push({
      name: nameAt(name), mode, value: mode === OUTPUT_LOW ? LOW : HIGH,
    }) - 1,
    pinRead,
    pinMode: (id, mode) => {
      pins[id].mode = mode;
      if (mode >= OUTPUT_LOW) pins[id].value = mode - OUTPUT_LOW;
    },
    pinWrite: (id, value) => { pins[id].value = value; },
    pinWatch: (id, config) => {
      watchers.set(id, { user: read32(config), edge: read32(config + 4), fn: read32(config + 8) });
      return 1;
    },
    timerInit: config => {
      const user = read32(config);
      const callback = read32(config + 4);
      return timers.push({ at: Infinity, fire: () => call(callback, user) }) - 1;
    },
    timerStart: (id, period, repeat) => Object.assign(timers[id], { at: now + period, period, repeat }),
    timerStop: id => { timers[id].at = Infinity; },
    i2cInit: config => {
      const [user, address, , , connect, read, write] =
        Array.from({ length: 7 }, (_, i) => read32(config + i * 4));
      i2c = { user, address, connect, read, write };
      return 0;
    },
    spiInit: config => {
      spi = { user: read32(config), done: read32(config + 20) };
      return 0;
    },
    spiStart: (_id, addr, capacity) => { spi.active = { addr, capacity, received: 0 }; },
    spiStop: spiFinish,
    framebufferInit: (width, height) => {
      data.setUint32(width, WIDTH, true);
      data.setUint32(height, HEIGHT, true);
      return 0;
    },
    bufferWrite: (_id, offset, ptr, size) => screen.set(bytes.subarray(ptr, ptr + size), offset),
    ...extra,
  };
  instance = new WebAssembly.Instance(new WebAssembly.Module(readFileSync(path)), { env });
  const drive = (name, value) => {
    const id = pin(name);
    const previous = pinRead(id);
    pins[id].driven = value;
    const watch = watchers.get(id);
    if (previous !== value && watch && watch.edge & (value === HIGH ? 1 : 2)) {
      call(watch.fn, watch.user, id, value);
    }
  };
  return {
    instance, bytes, nameAt, drive, screen,
    level: name => pinRead(pin(name)),
    i2cRead(reg) {
      assert.equal(i2c.address, 0x34);
      if (!call(i2c.connect, i2c.user, i2c.address, false)) return -1;
      assert.equal(call(i2c.write, i2c.user, reg), 1);
      assert.equal(call(i2c.connect, i2c.user, i2c.address, true), 1);
      return call(i2c.read, i2c.user);
    },
    i2cWrite(reg, value) {
      if (!call(i2c.connect, i2c.user, i2c.address, false)) return 0;
      return call(i2c.write, i2c.user, reg) && call(i2c.write, i2c.user, value);
    },
    spiWrite(isData, payload) {
      drive('DC', isData);
      drive('CS', LOW);
      let offset = 0;
      while (offset < payload.length) {
        const transfer = spi.active;
        assert.ok(transfer, 'CS low must arm the SPI receiver');
        const size = Math.min(transfer.capacity - transfer.received, payload.length - offset);
        bytes.set(payload.subarray(offset, offset + size), transfer.addr + transfer.received);
        offset += size;
        transfer.received += size;
        if (transfer.received === transfer.capacity) spiFinish();
      }
      drive('CS', HIGH);
    },
  };
}

const keypad = model('chips/tca8418.chip.wasm');
const panel = model('chips/epaper.chip.wasm');
keypad.instance.exports.chipInit();
panel.instance.exports.chipInit();

const logs = [];
let firmware;
firmware = model(resolve(output, 'demo.wasm'), {
  keyRead: reg => keypad.i2cRead(reg),
  keyWrite: (reg, value) => keypad.i2cWrite(reg, value),
  panelTx: (isData, ptr, size) => {
    panel.spiWrite(isData, firmware.bytes.slice(ptr, ptr + size));
    return 1;
  },
  panelReset: () => {
    panel.drive('RST', LOW);
    runFor(10000);
    panel.drive('RST', HIGH);
    runFor(10000);
  },
  panelWait: () => {
    for (let elapsed = 0; elapsed < 500000 && panel.level('BUSY'); elapsed += 2000) {
      runFor(2000);
    }
    return panel.level('BUSY') === LOW;
  },
  logEvent: (event, label, code) => {
    const message = [firmware.nameAt(event)];
    if (label) message.push(firmware.nameAt(label));
    if (code) message.push(`[${code}]`);
    logs.push(message.join(' '));
  },
});

function image(name) {
  const grayscale = panel.screen.filter((_, i) => i % 4 === 0);
  assert.ok(grayscale.includes(0), 'display must contain rendered black pixels');
  mkdirSync(output, { recursive: true });
  writeFileSync(resolve(output, `${name}.pgm`),
    Buffer.concat([Buffer.from(`P5\n${WIDTH} ${HEIGHT}\n255\n`), grayscale]));
}

function change(key, state) {
  const [, , row, col] = key;
  if (state) pressed.add(key.slice(2, 4));
  else {
    for (const position of pressed) {
      if (position[0] === row && position[1] === col) pressed.delete(position);
    }
  }
  runFor(20000);
}

function service() {
  assert.equal(keypad.level('INT'), LOW);
  assert.equal(firmware.instance.exports.service(), 1);
  assert.equal(keypad.level('INT'), HIGH);
}

const blank = Buffer.from(panel.screen);
panel.spiWrite(false, Uint8Array.of(0x24));
panel.spiWrite(true, Uint8Array.of(0));
assert.deepEqual(panel.screen, blank, 'writing panel RAM must not refresh the visible display');
panel.spiWrite(false, Uint8Array.of(0x20));
assert.equal(panel.level('BUSY'), HIGH);
runFor(79000);
assert.deepEqual(panel.screen, blank);
runFor(1000);
assert.equal(panel.level('BUSY'), LOW);
assert.notDeepEqual(panel.screen, blank);

assert.equal(firmware.instance.exports.boot(), 1);
assert.equal(logs.at(-1), 'DISPLAY Ready');
const ready = Buffer.from(panel.screen);
image('ready');

const frames = new Set();
for (const key of keys) {
  const [ref, value, row, col] = key;
  const label = labels.get(ref.toLowerCase());
  change(key, true);
  service();
  const newLogs = logs.slice(-2);
  assert.deepEqual(newLogs, [`KEY ${label} [${1 + 10 * row + col}]`, `DISPLAY ${label}`]);
  assert.notDeepEqual(panel.screen, ready);
  frames.add(panel.screen.toString('base64'));
  if (value === '7') image('key-7');
  if (value === 'M+') image('key-m-plus');
  const rendered = Buffer.from(panel.screen);
  const logSize = logs.length;
  runFor(150000);
  assert.equal(keypad.level('INT'), HIGH, 'held key should not generate repeats');
  change(key, false);
  service();
  assert.equal(logs.length, logSize, 'key release should not trigger a refresh');
  assert.deepEqual(panel.screen, rendered);
}
assert.equal(frames.size, 49, 'all 49 key labels must render distinctly');

const seven = keys.find(key => key[1] === '7');
for (let tap = 0; tap < 6; tap++) {
  change(seven, true);
  change(seven, false);
}
assert.equal(keypad.i2cRead(0x03), 10);
service();
assert.ok(logs.includes('KEYPAD OVERFLOW'));
assert.equal(keypad.i2cRead(0x03), 0);

const beforeFault = Buffer.from(panel.screen);
const equal = keys.find(key => key[1] === '=');
panel.drive('FAULT', LOW);
change(equal, true);
service();
assert.equal(logs.at(-1), 'DISPLAY ERROR =');
assert.deepEqual(panel.screen, beforeFault);
change(equal, false);
service();
panel.drive('FAULT', HIGH);
change(equal, true);
service();
assert.equal(logs.at(-1), 'DISPLAY =');
assert.notDeepEqual(panel.screen, beforeFault);
change(equal, false);
service();

keypad.drive('RST', LOW);
assert.equal(keypad.i2cRead(0x03), -1);
keypad.drive('RST', HIGH);
assert.equal(keypad.i2cRead(0x03), 0);
assert.equal(firmware.instance.exports.boot(), 1);
assert.deepEqual(panel.screen, ready);

writeFileSync(resolve(output, 'protocol-transcript.txt'), logs.join('\n') + '\n');
console.log('PASS: 49 distinct keys, release and hold, FIFO overflow, stuck BUSY recovery, reset');
