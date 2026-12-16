// A wasm allocation may grow memory, invalidating existing typed-array views.
// Never retain a heap view across a call back into the engine.
const encoder = new TextEncoder(), decoder = new TextDecoder();
export function strings(w) {
  function read(ptr) {
    if (!ptr) return '';
    const heap = new Uint8Array(w.memory.buffer);
    return decoder.decode(heap.subarray(ptr,heap.indexOf(0,ptr)));
  }
  function bytes(data, fn) {
    const ptr = w.allocate(data.length + 1);
    if (!ptr) throw Error('The browser ran out of memory');
    try {
      const dest = new Uint8Array(w.memory.buffer,ptr,data.length + 1);
      dest.set(data);
      dest[data.length] = 0;
      return fn(ptr);
    } finally { w.release(ptr); }
  }
  return {read,bytes,send:(s,fn)=>bytes(encoder.encode(s),fn)};
}
