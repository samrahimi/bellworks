import {circuit} from './circuits.js';

export const devices = {
  branch: {name:'Weighted branch', inputs:''},
  accumulator: {name:'Accumulator', inputs:'11'},
  and: {name:'AND gate', inputs:'11'},
  or: {name:'OR gate', inputs:'01'},
  majority: {name:'Majority vote', inputs:'101'},
  xor: {name:'XOR network', inputs:'10'}
};

export function selection(params) {
  const key=params.get('circuit');
  if (!Object.hasOwn(devices,key)) return;
  const pattern=params.get('in') || '', fallback=devices[key].inputs;
  const bits=Array.from(pattern.length===fallback.length && /^[01]+$/.test(pattern)?pattern:fallback,Number);
  const value=params.get('left');
  const chance=value && /^\d{1,3}$/.test(value) && +value<=100 ? Number(value)/100 : .65;
  const limit=params.get('threshold');
  const threshold=limit && /^\d{1,3}$/.test(limit) && +limit<=120 ? Number(limit) : 50;
  return {id:key,bits,chance,threshold};
}

export function loadCircuit(w,{send,read},{id,bits,chance,threshold}) {
  const plan=circuit(id,bits,chance,threshold);
  if (w.mode()!==0) w.edit();
  const ok=send(JSON.stringify(plan),p=>w.projectLoad(p,1,0,0,0));
  if (!ok) throw Error(read(w.projectError()));
  return plan;
}
