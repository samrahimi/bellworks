// Exercise the real orientation and button handlers with a simulated browser.
import assert from 'node:assert/strict';
import {setImmediate as settle} from 'node:timers/promises';
import {setupFullscreen} from './public/fullscreen.js';

function device({touch=true, supported=true, denyOnce=false}={}) {
  const orientation = Object.assign(new EventTarget(), {type:'portrait-primary'});
  const button = hidden => ({hidden, setAttribute(name,value) { this[name] = value; }});
  const controls = {'#fullscreen':button(false), '#fullscreen-prompt':button(true),
                    '#fullscreen-note':button(true)};
  const calls = [];
  const doc = Object.assign(new EventTarget(), {
    hidden:false, fullscreenEnabled:supported, fullscreenElement:null,
    documentElement:{}, querySelector:selector => controls[selector]
  });
  function changed(element) {
    doc.fullscreenElement = element;
    setImmediate(() => doc.dispatchEvent(new Event('fullscreenchange')));
  }
  if (supported) {
    doc.documentElement.requestFullscreen = async () => {
      calls.push('enter');
      if (denyOnce) {
        denyOnce = false;
        throw new TypeError('A user gesture is required');
      }
      changed(doc.documentElement);
    };
    doc.exitFullscreen = async () => {
      calls.push('exit');
      changed(null);
    };
  }
  const matchMedia = query => Object.assign(new EventTarget(), {
    matches: touch && /pointer:\s*coarse/.test(query)
  });
  const navigator = {maxTouchPoints:touch ? 5 : 0};
  Object.defineProperty(globalThis,'navigator',{configurable:true,value:navigator});
  const platform = {screen:{orientation}, document:doc, matchMedia};
  Object.assign(globalThis,platform,{window:Object.assign(new EventTarget(),platform,{navigator})});
  setupFullscreen();
  return {
    calls, prompt:controls['#fullscreen-prompt'], toggle:controls['#fullscreen'],
    async rotate(type) {
      orientation.type = type;
      orientation.dispatchEvent(new Event('change'));
      await settle();
    }
  };
}

const phone = device();
await phone.rotate('portrait-secondary');
assert.deepEqual(phone.calls, []);
await phone.rotate('landscape-primary');
await phone.rotate('landscape-secondary');
assert.deepEqual(phone.calls, ['enter']);
await phone.rotate('portrait-primary');
assert.deepEqual(phone.calls, ['enter','exit']);

// A manual choice survives rotation in either direction.
await phone.toggle.onclick();
await settle();
await phone.rotate('landscape-primary');
await phone.rotate('portrait-primary');
assert.deepEqual(phone.calls, ['enter','exit','enter']);

const blocked = device({denyOnce:true});
await blocked.rotate('landscape-primary');
assert.equal(blocked.prompt.hidden,false);
await blocked.prompt.onclick();
await settle();
assert.deepEqual(blocked.calls,['enter','enter']);
assert.equal(blocked.prompt.hidden,true);

const desktop = device({touch:false});
await desktop.rotate('landscape-primary');
assert.deepEqual(desktop.calls,[]);
const unsupported = device({supported:false});
await unsupported.rotate('landscape-primary');
assert.equal(unsupported.toggle.hidden,true);
assert.deepEqual(unsupported.calls,[]);
console.log('Landscape fullscreen, manual control, retry and unsupported devices passed.');
