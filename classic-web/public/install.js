// Capture the browser's one-use install offer before the WebGPU scene loads.
const dialog = document.querySelector('#install-dialog');
const title = dialog.querySelector('#install-title');
const copy = dialog.querySelector('#install-copy');
const steps = dialog.querySelector('#install-steps');
const accept = dialog.querySelector('#install-accept');
const dismiss = dialog.querySelector('#install-dismiss');
const dismissed = 'bellworks-install-dismissed';
const ios = /iPhone|iPad|iPod/.test(navigator.userAgent) ||
  (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
const mobile = ios || /Android/.test(navigator.userAgent);
let offer, installing = false;

function closeDialog() {
  try { sessionStorage.setItem(dismissed, '1'); } catch { /* Private browsing. */ }
  dialog.close();
}
function installed() {
  document.documentElement.dataset.installed = 'true';
  offer = null;
  closeDialog();
}
function standalone() {
  return navigator.standalone ||
    matchMedia('(display-mode: standalone), (display-mode: minimal-ui), (display-mode: window-controls-overlay)').matches;
}

function recommend() {
  if (dialog.open || document.documentElement.dataset.installed || standalone()) return;
  title.textContent = 'Install Bellworks';
  copy.textContent = mobile
    ? 'For the best experience, add Bellworks to your Home Screen. Open it with one tap and give your marble runs the whole screen.'
    : 'We recommend installing Bellworks for more room to build. It opens in its own window without browser tabs or the address bar.';
  dialog.setAttribute('aria-describedby', copy.id);
  copy.hidden = false;
  steps.hidden = true;
  accept.textContent = mobile ? 'Add to Home Screen' : 'Install app';
  accept.hidden = false;
  dialog.showModal();
}

function instructions() {
  const macSafari = /Macintosh/.test(navigator.userAgent) && /Version\/.*Safari/.test(navigator.userAgent);
  const lines = ios ? [
    'In Safari, tap Share. You may find it in the page menu.',
    'Choose Add to Home Screen.',
    'Turn on Open as Web App if shown, then tap Add.'
  ] : mobile ? [
    'Open the browser menu next to the address bar.',
    'Choose Install app or Add to Home screen, then confirm.'
  ] : macSafari ? [
    'In the Safari File menu, choose Add to Dock.',
    'Confirm the name and click Add.'
  ] : [
    'Look for the install icon in the address bar.',
    'In Chrome, you can also open the menu and choose Cast, save, and share → Install page as app.'
  ];
  title.textContent = ios ? 'Add to Home Screen' : 'How to install';
  dialog.setAttribute('aria-describedby', steps.id);
  copy.hidden = true;
  steps.replaceChildren(...lines.map(line => {
    const item = document.createElement('li');
    item.textContent = line;
    return item;
  }));
  steps.hidden = false;
  accept.hidden = !offer;
  dismiss.focus({preventScroll:true});
}

async function install() {
  if (installing) return;
  const prompt = offer;
  offer = null;
  if (!prompt && typeof navigator.install !== 'function') return instructions();
  installing = true;
  try {
    // Both APIs must be invoked while the initiating click is still active.
    if (prompt) {
      const choice = await prompt.prompt() ?? await prompt.userChoice;
      if (choice.outcome === 'dismissed') return closeDialog();
    } else {
      await navigator.install();
    }
    installed();
  } catch (error) {
    if (error.name === 'AbortError') closeDialog();
    else instructions();
  } finally {
    installing = false;
  }
}

document.querySelector('#help [data-install]').onclick = () => {
  document.querySelector('#help').close();
  recommend();
};
accept.onclick = install;
dismiss.onclick = closeDialog;
dialog.addEventListener('cancel', closeDialog);
window.addEventListener('beforeinstallprompt', event => {
  event.preventDefault();
  offer = event;
  // A mobile browser can first qualify the site on the user's initial tap.
  // If activation has expired, expose a fresh button instead of auto-prompting.
  if (dialog.open && !steps.hidden) {
    if (navigator.userActivation?.isActive) install();
    else accept.hidden = false;
  }
});
window.addEventListener('appinstalled', installed);
window.addEventListener('bellworks-install', recommend);

function onLaunch() {
  if (standalone()) return installed();
  if (location.hash === '#classic' || new URLSearchParams(location.search).has('circuit') || window.top !== window) return;
  try { if (sessionStorage.getItem(dismissed)) return; } catch { /* Private browsing. */ }
  // Let the app finish loading first so startup errors are never obscured.
  const startup = document.querySelector('#startup');
  if (startup.hidden) return recommend();
  const ready = new MutationObserver(() => {
    if (!startup.hidden) return;
    ready.disconnect();
    recommend();
  });
  ready.observe(startup, {attributes:true, attributeFilter:['hidden']});
}
onLaunch();
