// A real screen rotation can authorize fullscreen on some mobile browsers.
// Keep the request inside the orientation event, with an explicit tap fallback.
export function setupFullscreen() {
  const root = document.documentElement;
  const button = document.querySelector('#fullscreen');
  const prompt = document.querySelector('#fullscreen-prompt');
  const note = document.querySelector('#fullscreen-note');
  button.hidden = !(document.fullscreenEnabled && root.requestFullscreen && document.exitFullscreen);
  if (button.hidden) return;

  const orientation = screen.orientation;
  const landscape = () => orientation?.type
    ? orientation.type.startsWith('landscape') : Math.abs(window.orientation) === 90;
  let wide = landscape(), automatic = false, pending = false, timer;
  function clear() {
    clearTimeout(timer);
    prompt.hidden = note.hidden = true;
  }
  function refresh() {
    const full = Boolean(document.fullscreenElement);
    if (!full) automatic = false;
    clear();
    button.title = full ? 'Exit full screen' : 'Full screen';
    button.setAttribute('aria-label',button.title);
    button.setAttribute('aria-pressed',String(full));
  }
  async function change(rotate = false) {
    if (pending) return;
    clear();
    pending = true;
    const exiting = Boolean(document.fullscreenElement);
    try {
      if (exiting) {
        await document.exitFullscreen();
      } else {
        await root.requestFullscreen();
        automatic = rotate;
      }
      refresh();
    } catch {
      if (rotate && !exiting) {
        if (!wide || document.hidden) return;
        prompt.hidden = false;
      } else {
        note.textContent = exiting ? 'Use your browser to exit full screen.' :
          'Your browser blocked full screen.';
        note.hidden = false;
      }
      timer = setTimeout(clear, 6000);
    } finally {
      pending = false;
    }
    // The device may have turned back during the transition.
    if (automatic && !wide && !exiting && document.fullscreenElement) await change(true);
  }
  button.onclick = prompt.onclick = () => change();
  document.addEventListener('fullscreenchange',refresh);
  refresh();

  function turned() {
    const before = wide;
    wide = landscape();
    if (before === wide) return;
    clear();
    if (document.hidden || !matchMedia('(pointer: coarse)').matches ||
        matchMedia('(display-mode: standalone)').matches) return;
    if (wide && !document.fullscreenElement) return change(true);
    if (!wide && automatic && document.fullscreenElement) return change(true);
  }
  // Window resize also fires on keyboard display, browser chrome changes and
  // desktop window resizing. Only listen to device orientation transitions.
  if (orientation?.addEventListener) orientation.addEventListener('change',turned);
  else window.addEventListener('orientationchange',turned);
}
