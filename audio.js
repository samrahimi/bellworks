// The browser resamples Foley's mono 44.1 kHz buffers to the output device.
export function createAudio(wasm) {
    const rate = wasm.audioRate();
    const frames = wasm.audioFrames();
    const queued = new Set();
    let context, enabled = false, suspended = false, next = 0;

    function suspend() {
        if (!context || suspended) return;
        suspended = true;
        // Freeze the audio clock along with the simulation when the tab hides.
        context.suspend().catch(() => {});
    }

    function setEnabled(on) {
        if (on && !context) {
            // Only create/unlock audio during a user gesture.
            try {
                context = new AudioContext({ latencyHint: "interactive" });
            } catch {
                return false;
            }
        }
        enabled = Boolean(on);
        wasm.audioEnabled(enabled);
        if (enabled) {
            suspended = false;
            context.resume().catch(() => {});
        } else {
            for (const source of queued) source.stop();
            queued.clear();
            next = 0;
            suspend();
        }
        return enabled;
    }

    function update() {
        if (!enabled || document.hidden) return;
        if (suspended) {
            suspended = false;
            context.resume().catch(() => {});
        }
        if (context.state !== "running") return;
        const now = context.currentTime;
        // Keep 50–70 ms ready. After a long frame, skip the gap instead of
        // generating a burst of old audio to catch up.
        if (next <= now) next = now + 0.006;
        while (next < now + 0.05) {
            const ptr = wasm.audioBlock();
            const buffer = context.createBuffer(1, frames, rate);
            buffer.copyToChannel(new Float32Array(wasm.memory.buffer, ptr, frames), 0);
            const source = context.createBufferSource();
            source.buffer = buffer;
            source.connect(context.destination);
            source.onended = () => queued.delete(source);
            queued.add(source);
            source.start(next);
            next += buffer.duration;
        }
    }

    return { setEnabled, update, suspend };
}
