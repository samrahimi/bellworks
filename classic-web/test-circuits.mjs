// Exercise the same saved projects, 120 Hz simulation and telemetry as Studio.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {loadEngine} from './public/engine.js';
import {strings} from './public/bridge.js';
import {circuit} from './public/circuits.js';

const w = await loadEngine(readFileSync(new URL('./public/studio.wasm', import.meta.url)),1); // Fixed seed for reproducible route tests.
const {read,send} = strings(w);

function start(project) {
  if (w.mode() !== 0) w.edit();
  const loaded = send(JSON.stringify(project), p => w.projectLoad(p,0,0,0,0));
  assert(loaded, read(w.projectError()));
  w.key(49,1); // Space
  w.key(49,0);
  assert.equal(w.mode(),1);
}

function finish() {
  const colors = new Set();
  const routes = [];
  let signal;
  for (let frame = 0; frame < 200 && w.phase() !== 11; ++frame) {
    w.frame(.125,16/9);
    colors.add(new Float32Array(w.memory.buffer,w.telemetry(),8)[7]);
    signal = JSON.parse(read(w.signalState()));
    if (signal.left + signal.right > routes.length) routes.push(signal.left);
  }
  const status = read(w.statusText());
  assert.equal(w.phase(),11,status);
  return {signal,status,colors,routes};
}

// Both lanes are connected. Only the boosted pulse should reach a bell.
start(circuit('branch',[]));
const mixed = finish();
assert(mixed.signal.left > 0 && mixed.signal.right > 0);
assert.equal(mixed.routes.length,8);
w.scrub(0,1);
assert.deepEqual(finish(),mixed,'Rewinding changed a branch decision');
for (const chance of [0,1]) {
  start(circuit('branch',[],chance));
  const {signal,status} = finish();
  assert.equal(signal.left,8*chance);
  assert.equal(signal.right,8*(1-chance));
  assert.equal(signal.output,!!chance);
  assert.equal(status,chance ? 'Run complete' : 'Synapse absorbed');
  assert(Math.abs(signal.synapses[1-chance].impact - (chance ? 80 : 30)) < 1);
  assert.equal(signal.synapses[chance].impact,0);
}
console.log('Branch endpoints, independent releases and replay passed.');

// The expected bits are in binary input order (00, 01, 10, 11, ...).
for (const [id,table] of Object.entries({and:'0001', or:'0111', xor:'0110', majority:'00010111'})) {
  const forces = [];
  for (let i = 0; i < table.length; ++i) {
    const bits = i.toString(2).padStart(Math.log2(table.length),'0');
    const expected = table[i] === '1', label = id+' '+bits;
    const project=circuit(id,Array.from(bits,Number));
    assert.equal(send(JSON.stringify(project),w.bellOutput),Number(expected),label+' preview');
    start(project);
    const {signal:{synapses,output},status,colors} = finish();
    assert.equal(output,expected,label);
    assert.equal(status,expected ? 'Run complete' : 'Synapse absorbed',label);
    assert.equal(synapses.length,id === 'xor' ? 2 : 1,label);
    assert.equal(synapses.at(-1).fired,expected,label);
    assert.equal(colors.size,1 + synapses.filter(s => s.fired).length,label);
    for (const [index,s] of synapses.entries()) {
      assert.equal(s.impact > 0,index === 0 || i !== 0,label);
      assert.equal(s.fired,s.impact > s.threshold,label);
      assert(Math.abs(s.impact - s.threshold) > 4,label+' too close to threshold');
    }
    forces.push(synapses.map(s => s.impact.toFixed(1)).join('/'));
  }
  console.log(id,table,'passed. Impacts (N)',forces.join(', '));
}

// Test the actual drops, the independently simulated table and the stored
// charge. A single open input can reach either socket but cannot fire at 50 N.
for (const [threshold,table] of [[30,'0111'],[50,'0001'],[90,'0000']]) {
  for (const [i,value] of Array.from(table).entries()) {
    const bits=Array.from(i.toString(2).padStart(2,'0'),Number);
    const project=circuit('accumulator',bits,.65,threshold);
    const hits=bits[0]+bits[1];
    assert.equal(send(JSON.stringify(project),w.bellOutput),Number(value));
    start(project);
    const {signal}=finish();
    const device=signal.synapses.at(-1);
    assert.equal(Number(signal.output),Number(value));
    assert.equal(device.hits,hits);
    assert.equal(device.fires,threshold===30?hits:Number(value));
    assert.equal(device.threshold,threshold);
    assert.equal(device.fired,value==='1');
    assert.equal(Math.round(device.charge*10),device.fired?0:367*hits);
    if (hits===2 && threshold===50) {
      assert(Math.abs(device.total-2*device.impact)<.001);
      w.scrub(.5,0);
      const saved=JSON.parse(read(w.signalState())).synapses.at(-1);
      assert.equal(saved.hits,1);
      assert.equal(saved.charge,device.impact);
      assert.equal(saved.fires,0);
      w.scrub(0,1);
      assert.equal(JSON.parse(read(w.signalState())).synapses.at(-1).charge,0);
      assert.deepEqual(finish().signal,signal);
    }
  }
  console.log('Accumulator',threshold+' N',table,'passed.');
}
