import {loadEngine} from './engine.js';
import {createRenderer, qualities} from './gpu.js';
import {createAudio} from './audio.js';
import {setupFullscreen} from './fullscreen.js';
import {createProjects} from './projects.js';
import {createCustom} from './custom.js';
import {strings} from './bridge.js';
import {workshop, graph, inputValue} from './workshop.js';

const $ = selector => document.querySelector(selector);
const canvas = $('#scene'), studio = $('#studio'), hud = $('main'), startup = $('#startup');
const BUILD=0, TEST=1, CLASSIC=2, DONE=11;
let failed = false;
function fail(error) {
  if (failed) return;
  failed = true;
  console.error(error);
  hud.hidden = studio.hidden = true;
  startup.hidden = false;
  startup.textContent = error.message || String(error);
}

async function start() {
  const response = await fetch('./studio.wasm');
  if (!response.ok) throw new Error('Missing studio.wasm. Run ./build in classic-web.');
  const w = await loadEngine(await response.arrayBuffer());
  const {send,read} = strings(w);
  const audio = createAudio(w);
  const gpu = await createRenderer(canvas,w,fail);
  let preset = matchMedia('(pointer:coarse)').matches ? 1 : 0;
  await gpu.quality(qualities[preset]);
  const ui = workshop(gpu,selectTool);
  let idle=0, previous, measuredAt, frames=0, endHold=0, audioOn=false;
  let showHUD=true, mode=-1, revision=0, lastState='', tip=false, dirty=true, drag=null, placing=false;
  const trace=graph(w,redraw);
  function redraw() { idle=0; }
  function invalidate() { dirty=true; redraw(); }
  function notify(s) { send(s,w.note); invalidate(); }
  const projects=createProjects(w,notify);
  const custom=createCustom(w,notify,()=>{ ui.clear(); lastState=''; invalidate(); });
  try { await custom.init(); } catch (e) { notify('Custom parts · '+e.message); }
  // A shared example is a scratch copy. Don't read or replace the owner's draft.
  const query=new URLSearchParams(location.search);
  const demos=query.has('circuit') && await import('./circuit-links.js');
  const example=demos && demos.selection(query);
  if (example) {
    demos.loadCircuit(w,{send,read},example);
    notify('Demo copy · Use Save to keep changes. Your usual draft is safe.');
  } else {
    w.starterPlan();
    await projects.restore();
  }
  if (location.hash === '#classic') {
    const button=JSON.parse(read(w.studioState())).targets.find(t=>t.name==='Classic');
    w.pointer(button.x+10,button.y+10);
    w.button(0,1,0);
    w.button(0,0,0);
  }

  function refresh() {
    if (revision !== w.revision()) {
      revision=w.revision();
      projects.autosave();
    }
    if (mode !== w.mode()) {
      mode=w.mode();
      setControls(true); endHold=idle=0; previous=measuredAt=undefined;
      studio.hidden=mode!==BUILD; hud.hidden=mode===BUILD;
      document.title=['Bellworks · Workshop','Bellworks · Test run','Bellworks · Classic'][mode];
      if (mode===CLASSIC) w.action(1);
      dirty=true;
    }
    if (mode===BUILD && (dirty || tip!==!!w.tipVisible())) {
      tip=!!w.tipVisible();
      dirty=false;
      const state=read(w.studioState());
      if (lastState!==state) {
        lastState=state;
        const view=JSON.parse(state);
        placing=view.placing;
        ui.display(view);
      }
    }
  }
  const files={
    Open:projects.open,Save:projects.save,JumpDemo:projects.jump,Decal:projects.decal,
    Guide:custom.guide,Folder:custom.folder,Import:custom.importOBJ,Reload:custom.reload,
    Help:()=>$('#help').showModal(),
    SetValue:()=>inputValue(JSON.parse(read(w.valueSpec())),number=>{
      const ok=w.setValue(number);
      invalidate();refresh();
      return ok;
    })
  };
  function changed() {
    invalidate();
    const request=read(w.request());
    if (request) {
      const call=files[request];
      if (call) Promise.resolve(call()).catch(e=>notify(e.message)).finally(()=>{invalidate(); refresh();});
    }
    refresh();
  }

  const follow=$('#follow'),play=$('#play'),sound=$('#sound'),quality=$('#quality');
  const fps=$('#fps'),time=$('time'),phase=$('#phase'),speed=$('#speed');
  function action(code) {
    w.action(code);
    endHold=0;
    redraw();
    if (code===1 || code===2) previous=undefined;
  }
  const toggle=$('#toggle-controls');
  function setControls(visible) {
    showHUD=visible;
    hud.classList.toggle('quiet',!visible);
    const label=visible?'Hide controls':'Show controls';
    toggle.title=label+' (H)';
    toggle.setAttribute('aria-label',label);
    toggle.setAttribute('aria-expanded',String(visible));
    redraw();
  }
  toggle.onclick=()=>setControls(!showHUD);
  play.onclick=()=>action(1);
  $('#reset').onclick=()=>action(2);
  speed.onclick=()=>action(3);
  follow.onclick=()=>action(4);
  $('#home').onclick=()=>action(5);
  $('#back').onclick=()=>{w.edit();changed();};
  sound.onclick=()=>{
    audioOn=audio.setEnabled(!audioOn);
    sound.setAttribute('aria-pressed',String(audioOn));
    sound.title=audioOn?'Mute (M)':'Sound on (M)';
  };
  setupFullscreen();
  quality.onclick=async ()=>{
    quality.disabled=true;
    try {
      preset=(preset+1)%qualities.length;
      await gpu.quality(qualities[preset]);
      redraw(); measuredAt=undefined;
    } catch (e) { fail(e); }
    finally { quality.disabled=false; }
  };

  // Map DOM key names to the original controller's virtual key codes.
  const keys={KeyA:0,KeyS:1,KeyD:2,KeyW:13,ArrowUp:126,ArrowDown:125,ArrowLeft:123,ArrowRight:124,
    Equal:24,Minus:27,KeyX:7,Space:49,Enter:36,KeyV:9,KeyR:15,KeyQ:12,KeyE:14,KeyC:8,Home:115,
    KeyG:5,KeyP:35,KeyK:40,KeyT:17,KeyZ:6,KeyY:16,Delete:117,Backspace:51,Escape:53,
    BracketRight:30,BracketLeft:33,KeyB:11,KeyF:3};
  const held=new Set();
  window.addEventListener('keydown', e=>{
    if ($('dialog[open]') || e.altKey) return;
    let code=e.code;
    if (e.metaKey || e.ctrlKey) {
      if (mode!==BUILD || !['KeyZ','KeyY','KeyS','KeyO'].includes(code)) return;
      e.preventDefault();
      if (code==='KeyS' || code==='KeyO') {
        if (!e.repeat) (code==='KeyS'?projects.save:projects.open)().finally(invalidate);
        return;
      }
      if (!e.repeat) {
        const k=keys[e.shiftKey?'KeyY':code];
        w.key(k,1); w.key(k,0);
        changed();
      }
      return;
    }
    if (code==='Enter' && e.target.tagName==='BUTTON') return;
    if (mode===BUILD && code==='Escape' && ui.dismiss()) return;
    if (mode!==BUILD && ['KeyM','KeyH','KeyQ'].includes(code)) {
      if (e.repeat) return;
      if (code==='KeyM') sound.click();
      if (code==='KeyQ') quality.click();
      if (code==='KeyH') toggle.click();
      return;
    }
    if (keys[code]==null) return;
    e.preventDefault();
    if (e.repeat) return;
    if (mode!==BUILD && ['Space','Enter','KeyR'].includes(code)) return action(code==='KeyR'?2:1);
    const k=keys[code];
    held.add(k);w.key(k,1);
    changed();
  });
  window.addEventListener('keyup',e=>{
    const key=keys[e.code];
    if (held.delete(key)) { w.key(key,0); invalidate(); }
  });
  window.addEventListener('blur',()=>{
    held.clear(); drag=null; fingers.clear(); w.blur(); invalidate();
  });
  let scale=1, originX=0, originY=0;
  function resize() {
    const width=canvas.clientWidth, height=canvas.clientHeight;
    if (!width || !height) return;
    scale=Math.min(width/1600,height/900);
    // The camera expands around the center. The DOM can use the full viewport.
    originX=(width/scale-1600)/2;
    originY=(height/scale-900)/2;
    invalidate();
  }
  new ResizeObserver(resize).observe(canvas);
  document.addEventListener('visibilitychange',()=>{
    previous=measuredAt=undefined;
    if (document.hidden) audio.suspend();
    invalidate();
  });
  const fingers=new Map();
  function pinchDistance() {
    const [a,b]=fingers.values();
    return Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY);
  }
  function pointAtButton(button) {
    return w.pointer(Number(button.dataset.x),Number(button.dataset.y),0);
  }
  function pointer(e) {
    // Captured drags still need to distinguish the visible controls from the
    // canvas. Tools use the editor's coordinates at every screen size.
    // Camera drags continue in scene coordinates even across a button.
    const hit=placing && canvas.hasPointerCapture(e.pointerId)
      ? document.elementFromPoint(e.clientX,e.clientY) : e.target;
    if (hit!==canvas) {
      const button=hit?.closest('[data-tool]');
      return button ? pointAtButton(button) : w.pointer(-1,-1,1);
    }
    return w.pointer(e.clientX/scale-originX,e.clientY/scale-originY,1);
  }
  // Send the same logical point for mouse, pen and touch. Capture on the
  // persistent scene canvas, since its source tile may be rebuilt on selection.
  function press(e) {
    if (e.button>2) return;
    e.preventDefault();
    canvas.setPointerCapture(e.pointerId);
    fingers.set(e.pointerId,e);
    if (fingers.size>1) { w.blur(); drag=null; invalidate();return; }
    drag=e.button===0?0:1;
    if (mode===BUILD) {
      ui.dismiss();
      pointer(e);
      w.button(drag,1,Number(e.shiftKey||e.metaKey||e.ctrlKey));
      changed();
    }
  }
  canvas.oncontextmenu=e=>e.preventDefault();
  canvas.onpointerdown=press;
  studio.onpointerdown=e=>{if (e.target.closest('[data-tool=Tile]')) press(e);};
  function selectTool(b) {
    pointAtButton(b);
    w.button(0,1,0); w.button(0,0,0);
    changed();
  }
  studio.onclick=e=>{
    const b=e.target.closest('button');
    if (!b || b.disabled || (b.dataset.tool==='Tile' && e.detail)) return;
    if (!ui.activate(b)) selectTool(b);
  };
  canvas.onpointermove=e=>{
    const old=fingers.get(e.pointerId);
    if (old) {
      const distance=fingers.size===2?pinchDistance():0;
      fingers.set(e.pointerId,e);
      if (distance>0) {w.zoom(Math.log(Math.max(1,pinchDistance())/distance));redraw();return;}
    }
    if (mode===BUILD) {
      canvas.style.cursor=pointer(e)?'pointer':drag===null?'grab':'grabbing';
      // Hover highlighting and camera motion are drawn by C++. Only a
      // placement preview changes the inspector as the pointer moves.
      if (placing) dirty=true;
      redraw();
    } else if (old && drag!==null) {
      const dx=e.clientX-old.clientX,dy=e.clientY-old.clientY;
      if (drag || e.shiftKey) w.pan(dx*900/innerHeight,dy*900/innerHeight);
      else w.orbit(dx*4.5/innerHeight,dy*4.5/innerHeight);
      redraw();
    }
  };
  canvas.onpointerup=e=>{
    fingers.delete(e.pointerId);
    if (drag===null) return;
    if (mode===BUILD) {pointer(e);w.button(drag,0,0);changed();}
    drag=null;
  };
  canvas.onlostpointercapture=e=>{
    if (fingers.delete(e.pointerId)) {drag=null;w.blur();invalidate();}
  };
  canvas.addEventListener('wheel',e=>{
    e.preventDefault();
    const factor=e.ctrlKey?.01:e.deltaMode?.05:.0018;
    w.zoom(Math.max(-.235,Math.min(.235,-e.deltaY*factor)));redraw();
  },{passive:false});
  canvas.ondblclick=()=>{if (mode!==BUILD) action(5);};

  const setText=(e,value)=>{if (e.textContent!==value) e.textContent=value;};
  function updateHUD() {
    const id=w.phase(),paused=w.paused(),playing=!paused && id>0 && id!==DONE;
    // The small pause/resume button stays live with the rest of the HUD hidden.
    const label=playing?'Pause':paused?'Resume':id===DONE?'Drop again':'Drop marble';
    if (play.getAttribute('aria-label')!==label) {
      play.querySelector('span').textContent=label;
      play.dataset.playing=String(playing);
      play.setAttribute('aria-label',label);
      play.title=label+' (Space)';
    }
    if (!showHUD) return;
    const following=Boolean(w.following());
    setText(phase,paused?'Paused':read(w.statusText()));
    phase.classList.toggle('idle',!playing);
    setText(time,w.elapsed().toFixed(2).padStart(5,'0')+' s');
    setText(speed,({'1':'1×','0.5':'½×','0.25':'¼×','2':'2×'})[w.rate()]);
    setText(follow.querySelector('span'),following?'Following':'Follow');
    follow.setAttribute('aria-pressed',String(following));
    setText(quality.querySelector('span'),qualities[preset]);
    quality.title=qualities[preset]+' · '+canvas.width+' × '+canvas.height+' · Change quality (Q)';
    trace(mode===TEST);
  }
  function frame(t) {
    if (failed) return;
    const dt=previous==null?0:Math.max(0,Math.min((t-previous)*.001,.125));
    previous=t;
    if (mode===CLASSIC && w.phase()===DONE) {
      endHold+=dt;
      if (endHold>=1.3) action(1);
    }
    if (held.size || w.tipVisible()) redraw();
    if (mode===BUILD || w.paused() || w.phase()===0 || (mode===TEST && w.phase()===DONE)) idle+=dt;
    else idle=0;
    refresh();
    if (idle<1.5) {
      w.frame(dt,canvas.clientWidth/canvas.clientHeight);
      gpu.render();
      if (measuredAt==null) {measuredAt=t;frames=0;}
      else frames++;
      if (t-measuredAt>=1000) {
        setText(fps,Math.round(frames*1000/(t-measuredAt))+' fps');
        measuredAt=t;frames=0;
      }
      if (mode!==BUILD) updateHUD();
    } else {
      setText(fps,'– fps');
      measuredAt=undefined;
    }
    audio.update();
    requestAnimationFrame(animate);
  }
  function animate(t) {try {frame(t);} catch (e) {fail(e);}}
  resize(); refresh();
  w.frame(0,canvas.clientWidth/canvas.clientHeight);
  await gpu.warmup();
  if (!failed) {
    startup.hidden=true;
    requestAnimationFrame(animate);
  }
}
start().catch(fail);
