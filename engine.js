// Standalone reactor, with no host file handles or environment variables.
export async function loadEngine(bytes, seed=crypto.getRandomValues(new Uint32Array(1))[0]) {
  const {instance} = await WebAssembly.instantiate(bytes, {
    env: {emscripten_notify_memory_growth() {}},
    wasi_snapshot_preview1: {
      fd_close: () => 8, fd_seek: () => 8, fd_write: () => 8,
      environ_sizes_get(count, size) {
        const heap = new Uint32Array(instance.exports.memory.buffer);
        heap[count/4] = heap[size/4] = 0;
        return 0;
      },
      environ_get: () => 0
    }
  });
  const engine = instance.exports;
  engine._initialize();
  engine.init(seed);
  return engine;
}
