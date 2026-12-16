import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {strings} from './public/bridge.js';
import {loadEngine} from './public/engine.js';

const file = name => readFileSync(new URL('public/' + name, import.meta.url));
const w = await loadEngine(file('studio.wasm'));
const {read, send, bytes} = strings(w);
const state = () => JSON.parse(read(w.studioState()));
const project = () => JSON.parse(read(w.projectJSON()));
const frame = (dt=0) => w.frame(dt, 16/9);
const status = () => read(w.statusText());

function click(x, y, extend=false) {
  assert(w.pointer(x,y));
  w.button(0,1,extend);
  w.button(0,0,extend);
}
function tap(name, value) {
  const t = state().targets.find(t => t.name === name &&
    (value === undefined || t.value === value || t.id === value));
  assert(t, 'Missing target ' + name + ' ' + (value ?? ''));
  click(t.x + t.w/2, t.y + t.h/2);
}
function checkScene() {
  const stride = w.batchWords();
  const data = new Uint32Array(w.memory.buffer, w.batchesPtr(), stride*w.batchesCount());
  let instances = 0, triangles = 0;
  for (let i=0; i<data.length; i+=stride) {
    assert.equal(data[i+4], instances);
    instances += data[i+5];
    triangles += data[i+3] * data[i+5] / 3;
  }
  assert.equal(instances, w.instancesCount());
  assert(triangles > 0);
  return triangles;
}

w.starterPlan();
frame();
checkScene();
// With a tall viewport, a point that was under New in the Mac layout
// can be exposed canvas. It must never clear the current project.
const initial = project();
const newButton = state().targets.find(t => t.name === 'New');
w.pointer(newButton.x+20, newButton.y+20, 1);
w.button(0,1,0);
w.button(0,0,0);
assert.deepEqual(project(), initial);
for (const tab of state().targets.filter(t => t.name === 'Tab')) {
  tap('Tab', tab.value);
  for (const tile of state().targets.filter(t => t.name === 'Tile')) {
    w.thumbnail(tile.value);
    checkScene();
  }
}
tap('New');
tap('Tile','start');
tap('Tile','straight');
tap('SetValue',1);
assert.equal(read(w.request()), 'SetValue');
const {high,step} = JSON.parse(read(w.valueSpec()));
assert.equal(w.setValue(high+step), 0);
assert(w.setValue(3));
tap('Tile','straight');
tap('Top');
for (let i=0; i<16; ++i) frame(.125); // Let the overhead camera settle.

// Project a point on each straight rail into the editor's logical viewport.
function rail({x,y,z}, dz=0) {
  const m = new Float32Array(w.memory.buffer,w.uniformsPtr(),16);
  const clip = i => m[i]*(x+1) + m[i+4]*(y-.21) + m[i+8]*(z+dz) + m[i+12];
  return [800*(1+clip(0)/clip(3)), 450*(1-clip(1)/clip(3))];
}
const [gate,a,b] = project().pieces;
assert.equal(a.settings.length, 3);
assert.equal(b.x, a.x+3);
click(...rail(a), true); // Extend the selection.
assert.equal(state().piece.selection, 2);
tap('Group');
assert(state().group);
const before = project();
w.pointer(...rail(b));
w.button(0,1,0);
w.pointer(...rail(b,4));
assert(state().placing);
w.button(0,0,0);
const after = project();
assert.deepEqual(after.pieces.map(p => p.z), [gate.z,a.z+4,b.z+4]);
tap('Undo');
assert.deepEqual(project(), before);
tap('Redo');
assert.deepEqual(project(), after);
tap('Group');
assert(project().pieces.every(p => !p.group));

// A one-pixel PNG and its decoded RGBA payload, as supplied by the browser.
const png = 'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGMQsUn5DwAC0AG0vqck9wAAAABJRU5ErkJggg==';
bytes(Uint8Array.of(20,60,100,255), rgba => {
  assert(send(png, p => w.projectDecal(p,1,1,rgba)));
  const saved = project();
  assert.equal(saved.decal, png);
  tap('RemoveDecal');
  assert(!state().decal);
  assert(send(JSON.stringify(saved), p => w.projectLoad(p,0,1,1,rgba)));
  assert.deepEqual(project(), saved);
  frame();
  checkScene();
  assert.equal(send('{}', p => w.projectLoad(p,0,0,0,0)), 0);
  assert(read(w.projectError()));
  assert.deepEqual(project(), saved);
});
console.log('Workshop gallery, placement, grouping, history and projects passed.');

function telemetry() {
  const [,tracked,total,speed,,tick,last] = new Float32Array(w.memory.buffer,w.telemetry(),8);
  return {tracked,total,speed,tick,last};
}
function runJump() {
  tap('Test');
  const tracked = new Set();
  let airborne = false;
  for (let i=0; i<240 && status() !== 'Run complete'; ++i) {
    frame(.125);
    tracked.add(telemetry().tracked);
    if (status() === 'Airborne') airborne = true;
  }
  assert(airborne);
  assert.equal(status(), 'Run complete');
  assert.equal(tracked.size, telemetry().total);
  return telemetry().last;
}
tap('Example');
tap('JumpDemo');
assert.equal(read(w.request()), 'JumpDemo');
assert(send(file('jump.bellworks').toString(), p => w.projectLoad(p,2,0,0,0)));
assert(state().finding.ok);
assert.match(state().finding.message, /Jump caught/);
tap('Setup');
tap('Count',-1);
tap('Count',-1);
assert.equal(state().marbles, 1);
const single = runJump();
tap('Edit');
tap('Setup');
tap('Count',1);
tap('Count',1);
tap('Interval',1);
const {marbles,interval} = state();
assert.equal(marbles, 3);
assert.equal(interval, 2.5);
const last = runJump();
assert.equal(last, single + (marbles-1)*interval*120);
tap('Seek');
assert(w.paused());
assert(Math.abs(telemetry().tick-last/2) < 5);
w.scrub(.25,0);
const sample = telemetry();
assert.equal(sample.tick, Math.round(last/4));
tap('Replay');
assert(!w.paused());
assert.equal(telemetry().tick, 0);
for (let i=0; i<sample.tick; ++i) frame(1/120);
assert.deepEqual(telemetry(), sample);
tap('Edit');
console.log('Jump diagnostics, timed releases, seek and replay passed.');

// Use the same keyboard events as the native Classic controls.
function key(code) { w.key(code,1); w.key(code,0); }
const Space = 49, F = 3, V = 9, R = 15;
tap('Classic');
frame();
console.log(w.instancesCount(), 'instances,', checkScene(), 'triangles per Classic pass');
const audio = () => new Float32Array(w.memory.buffer,w.audioBlock(),w.audioFrames());
assert(audio().every(x => x === 0));
w.audioEnabled(1);
key(Space);
assert(audio().some(x => Math.abs(x) > .01));
key(Space);
frame(.1);
assert.equal(w.elapsed(), 0);
key(F);
assert(w.following());
key(Space);
for (const rate of [1, .5, .25, 2]) {
  assert.equal(w.rate(), rate);
  const phases = new Set();
  let samples = 0;
  for (let i=0; status() !== 'Run complete' && i<2000/rate; ++i) {
    phases.add(w.phase());
    frame(1/60);
    const uniforms = new Float32Array(w.memory.buffer, w.uniformsPtr(), 92);
    assert(uniforms.every(Number.isFinite));
    while (samples < (i+1)*w.audioRate()/60) {
      const block = audio();
      assert(block.every(Number.isFinite));
      samples += block.length;
    }
  }
  assert.equal(status(), 'Run complete');
  assert.equal(phases.size, 10);
  console.log(rate, '× completed in', w.elapsed().toFixed(2), 'simulation seconds');
  key(V);
  key(Space);
}
key(R);
assert.equal(status(), 'Ready');
w.audioEnabled(0);
assert(audio().every(x => x === 0));
