import {loadEngine} from './engine.js';
import {createRenderer} from './gpu.js';
import {createAudio} from './audio.js';
import {strings} from './bridge.js';
import {circuit} from './circuits.js';
import {devices,selection,loadCircuit} from './circuit-links.js';

const $ = selector=>document.querySelector(selector);
const canvas=$('#scene');
const guides={
  branch: {
    type:'Probability', tab:'Branch',
    intro:'Eight marbles take independent turns at the fork. The left booster pushes hits past 50 N. The right pinwheel slows them down. Change the odds to run another batch.',
    steps:['Add a start gate near the middle of the board, then a Weighted branch from Custom.',
      'Connect a booster to the turquoise arm and a pinwheel to the amber arm. Set the booster to 8.',
      'Put a Synapse set to 50 N and a bell on each arm. Set eight marbles in timed releases.']
  },
  accumulator: {
    type:'Two-input synapse', tab:'Sum',
    intro:'A and B each deliver about 36.7 N, 1.5 seconds apart. One receptor stores the hits. When their sum exceeds the threshold, it releases a new marble and resets.',
    steps:['Tap Start gate twice to place parallel gates three units apart. Set two releases, 1.5 seconds apart.',
      'Add a three-unit straight rail to each gate. To switch an input off, replace its rail with a Synapse set to 120 N.',
      'Add an Accumulator from Custom to join the rails. Add a bell to the single outlet.',
      'Try 50 N to require both inputs, 30 N to fire on either hit, or 90 N to hold both hits.']
  },
  and: {
    type:'Logic gate', tab:'AND',
    intro:'Both inputs must be on to ring the bell. Each 1 lowers a rail by one metre. One drop delivers about 52 N, just short of the 57 N threshold.',
    steps:['Connect a start gate to two rails, each 2.5 units long. These are inputs A and B.',
      'Set Rise to 0 for an off input or −1 for an on input. Each drop adds energy.',
      'Add a Synapse from Custom and set its threshold to 57 N. Finish with a bell. Try lowering the threshold to 44 N to make OR.']
  },
  or: {
    type:'Logic gate', tab:'OR',
    intro:'Either input can ring the bell. A flat approach gives about 37 N. Turn on one ramp and the hit clears 44 N, releasing a fresh marble.',
    steps:['Add a start gate and two 2.5-unit rails. Each rail is a separate input.',
      'Set each rail’s Rise to −1 for a 1 or 0 for a 0.',
      'Add a Synapse at 44 N and a bell. The lower threshold accepts either drop. Try 57 N to make AND.']
  },
  majority: {
    type:'Single neuron', tab:'Majority',
    intro:'Three inputs have equal weight. Every 1 adds a one-metre drop. The neuron fires above 57 N, so two or three votes ring the bell.',
    steps:['Place a start gate at height 5.25 and add three rails of length 2.5.',
      'Give each on input a Rise of −1. The marble adds up the contributions as it rolls.',
      'Set the Synapse to 57 N and attach a bell. Try a −2 drop for input A to give that vote twice the weight.']
  },
  xor: {
    type:'Two-layer network', tab:'XOR',
    intro:'Exactly one input rings the bell. The first Synapse needs at least one downhill ramp. On the return, each active input adds a climb. Two climbs stop the second Synapse from firing.',
    steps:['Build OR with two 2.5-unit input rails and a 44 N Synapse. A 1 lowers a rail by one metre.',
      'Add a right U-turn of radius 2.5 and a booster set to 8 to give every pulse the same speed.',
      'Feed B and A into the next layer as negative weights. Use two more rails, each rising one metre if its input is on.',
      'Add a second Synapse at 65 N and a bell. One climb delivers about 70 N. Two deliver only 60 N.']
  }
};

const write=(node,value)=>{ if(node.textContent!==value) node.textContent=value; };
function fail(e) {
  $('#loading').hidden=false;
  $('#loading').textContent=e.message || String(e);
  console.error(e);
}

async function start() {
  const response=await fetch('./studio.wasm');
  const w=await loadEngine(await response.arrayBuffer());
  const bridge=strings(w), audio=createAudio(w);
  const gpu=await createRenderer(canvas,w,fail);
  await gpu.quality(matchMedia('(pointer:coarse)').matches?'Balanced':'High');
  const state=selection(new URLSearchParams(location.search)) || selection(new URLSearchParams('circuit=xor'));
  let {id,bits,chance,threshold}=state;
  let previous, idle=0, markers=[], meters=[], lastRead=-1;
  const DONE=11;
  const redraw=()=>{idle=0;};
  function button(label,onClick) {
    const b=document.createElement('button');
    b.setAttribute('aria-label',label);
    b.onclick=onClick;
    return b;
  }
  function setWeight() {
    chance=Number($('#weight').value)/100;
    $('#left').textContent='Left '+chance.toFixed(2);
    $('#right').textContent='Right '+(1-chance).toFixed(2);
  }
  // Probe the same simulation as playback. The table has no Boolean shortcut.
  function truthTable() {
    $('#patterns').replaceChildren();
    if (!bits.length) return;
    for (let i=0;i<2**bits.length;++i) {
      const pattern=i.toString(2).padStart(bits.length,'0');
      const row=Array.from(pattern,Number);
      const out=bridge.send(JSON.stringify(circuit(id,row,chance,threshold)),w.bellOutput);
      if (out<0) throw Error('Circuit could not reach its output.');
      const b=button(pattern+' gives '+out,()=>{bits=row.slice(); launch();});
      b.dataset.bits=pattern;
      b.innerHTML='<span>'+row.join('  ')+'</span><i>→</i><b class="'+(out?'one':'')+'">'+out+'</b>';
      $('#patterns').append(b);
    }
  }
  function select(next) {
    id=next;
    const guide=guides[id];
    document.title=devices[id].name+' · Bellworks Circuits';
    $('h1').textContent=devices[id].name;
    $('#type').textContent=guide.type;
    $('#intro').textContent=guide.intro;
    $('ol').replaceChildren(...guide.steps.map(step=>{
      const li=document.createElement('li'); li.textContent=step; return li;
    }));
    for(const link of document.querySelectorAll('nav a')) {
      if(link.dataset.id===id) link.setAttribute('aria-current','page');
      else link.removeAttribute('aria-current');
    }
    const fork=id==='branch';
    $('#switches').hidden=$('#table').hidden=$('#output').hidden=fork;
    $('#probability').hidden=$('#totals').hidden=!fork;
    $('#integration').hidden=$('#sum').hidden=id!=='accumulator';
    $('#threshold').value=threshold;
    $('#limit').textContent=threshold+' N';
    $('#weight').value=Math.round(100*chance);
    setWeight();
    $('#bits').replaceChildren(...bits.map((_,i)=>{
      const key='ABC'[i];
      const b=button('Input '+key,()=>{bits[i]^=1; launch();});
      b.innerHTML=key+'<b></b>'; return b;
    }));
    truthTable();
    launch();
  }
  function launch() {
    const query=new URLSearchParams({circuit:id});
    if(bits.length) query.set('in',bits.join(''));
    else query.set('left',Math.round(100*chance));
    if(id==='accumulator') query.set('threshold',threshold);
    history.replaceState(null,'','?'+query);
    $('#edit').href='./?'+query;
    for (const [i,b] of Array.from($('#bits').children).entries()) {
      b.setAttribute('aria-pressed',String(!!bits[i]));
      b.querySelector('b').textContent=bits[i];
    }
    for(const b of $('#patterns').children) {
      b.classList.toggle('selected',b.dataset.bits===bits.join(''));
    }
    const project=loadCircuit(w,bridge,{id,bits,chance,threshold});
    const integrating=id==='accumulator';
    const synapses=project.pieces.filter(p=>p.id===(integrating?'accumulator':'synapse'));
    const names=integrating?['Charge']:id==='branch'?['Left','Right']:id==='xor'?['Hidden','Output']:['Receptor'];
    meters=synapses.map((p,i)=>{
      const row=document.createElement('div');
      row.className='hit';
      row.style.setProperty('--limit',(p.settings.threshold/(integrating?1.2:1))+'%');
      row.innerHTML='<b>'+names[i]+'</b><span></span><small></small><div><i></i></div>';
      return row;
    });
    $('#hits').replaceChildren(...meters);
    markers=[];
    function pin(text,x,y,z,active=false) {
      const el=document.createElement('span');
      el.textContent=text; el.classList.toggle('active',active);
      markers.push({el,x,y,z});
    }
    for(const [i,bit] of bits.entries()) {
      const p=project.pieces[i+(integrating?2:1)];
      pin('ABC'[i]+' · '+bit,p.x+1.25,p.y+(integrating ? .5 : -bit/2),p.z,bit);
    }
    if(id==='branch') pin('Split',-2.5,3.25,0);
    for(const [i,p] of synapses.entries()) {
      if (integrating) pin(threshold+' N',p.x+3.5,p.y+.5,p.z+1.5);
      else pin(p.settings.threshold+' N',p.x+(p.dir===2?-1.5:1.5),p.y+.5,p.z);
    }
    $('#labels').replaceChildren(...markers.map(m=>m.el));
    w.startCircuit();
    previous=undefined;
    lastRead=-1;
    redraw();
  }
  function projectLabels() {
    const m=new Float32Array(w.memory.buffer,w.uniformsPtr(),16);
    const height=canvas.clientHeight;
    for (const {el,x,y,z} of markers) {
      const clip=i=>m[i]*x+m[i+4]*y+m[i+8]*z+m[i+12];
      const d=clip(3);
      el.hidden=d<=0;
      el.style.left=50*(1+clip(0)/d)+'%';
      el.style.top=.5*height*(1-clip(1)/d)-(height<500?12:19)+'px';
    }
  }
  function update() {
    const done=w.phase()===DONE, paused=!!w.paused();
    write($('#phase'),paused?'Paused':bridge.read(w.statusText()));
    write($('time'),w.elapsed().toFixed(1)+' s');
    write($('#run span'),done?'Run again':paused?'Resume':'Pause');
    $('#run').classList.toggle('running',!done&&!paused);
    const signal=JSON.parse(bridge.read(w.signalState()));
    const integrating=id==='accumulator';
    const sensors=integrating?signal.synapses.slice(-1):signal.synapses;
    for(const [i,s] of sensors.entries()) {
      const m=meters[i];
      m.classList.toggle('active',s.fired);
      if (integrating) {
        write(m.querySelector('span'),s.charge.toFixed(1)+' / '+s.threshold+' N');
        write(m.querySelector('small'),s.fired?'Fired':s.hits?'Stored':done?'No hit':'Waiting');
        m.querySelector('i').style.width=Math.min(100,s.charge/1.2)+'%';
        const hits=s.hits+' hit'+(s.hits===1?'':'s');
        const pulses=s.fires+' pulse'+(s.fires===1?'':'s');
        write($('#sum'),hits+' · '+s.total.toFixed(1)+' N '+(s.fired?'before reset':'stored')+' · '+pulses);
        continue;
      }
      write(m.querySelector('span'),(s.impact?s.impact.toFixed(1):'—')+' / '+s.threshold+' N');
      write(m.querySelector('small'),s.fired?'Fired':s.impact?'Absorbed':done?'No hit':'Waiting');
      m.querySelector('i').style.width=Math.min(100,s.impact)+'%';
    }
    if (id==='branch') {
      write($('#counts span:first-child'),'Left  '+signal.left);
      write($('#counts span:last-child'),'Right  '+signal.right);
    } else {
      const out=$('#output');
      write(out,signal.output?'Bell 1':done?'Bell 0':'Bell —');
      out.className=signal.output?'high':done?'low':'';
    }
  }
  function animate(t) {
    try {
      const dt=previous===undefined?0:Math.min(.125,(t-previous)/1000);
      previous=t;
      if (w.phase()===DONE || w.paused()) idle+=dt;
      else redraw();
      if (idle<1.2) {
        w.frame(dt,canvas.clientWidth/canvas.clientHeight);
        gpu.render();
        projectLabels();
        if (lastRead<0 || t-lastRead>60) {update(); lastRead=t;}
      }
      audio.update();
      requestAnimationFrame(animate);
    } catch(e) {fail(e);}
  }
  for(const [key,guide] of Object.entries(guides)) {
    const a=document.createElement('a');
    a.textContent=guide.tab;
    a.href='?circuit='+key;
    a.dataset.id=key;
    a.onclick=e=>{
      if(e.metaKey||e.ctrlKey||e.shiftKey||e.altKey) return;
      e.preventDefault(); bits=Array.from(devices[key].inputs,Number); select(key);
    };
    $('nav').append(a);
  }
  $('#counts').innerHTML='<span></span><span></span>';
  $('#threshold').oninput=e=>{ $('#limit').textContent=e.target.value+' N'; };
  $('#threshold').onchange=e=>{
    threshold=Number(e.target.value);
    truthTable();
    launch();
  };
  $('#weight').oninput=setWeight;
  $('#weight').onchange=launch;
  $('#restart').onclick=launch;
  $('#run').onclick=()=>{w.action(1);redraw();update();};
  $('#rate').onclick=()=>{w.action(3);write($('#rate'),w.rate()+'×');redraw();};
  $('#fit').onclick=()=>{w.action(5);redraw();};
  $('#sound').onclick=e=>{
    const b=e.currentTarget;
    b.setAttribute('aria-pressed',String(audio.setEnabled(b.getAttribute('aria-pressed')!=='true')));
  };
  document.addEventListener('visibilitychange',()=>{
    previous=undefined;
    if(document.hidden) audio.suspend();
    redraw();
  });
  const fingers=new Map();
  const gap=()=>{const [a,b]=fingers.values();return Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY);};
  canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId); fingers.set(e.pointerId,e);};
  canvas.onlostpointercapture=e=>fingers.delete(e.pointerId);
  canvas.onpointermove=e=>{
    const old=fingers.get(e.pointerId);
    if(!old) return;
    const dist=fingers.size===2?gap():0;
    fingers.set(e.pointerId,e);
    if(dist) w.zoom(Math.log(dist/Math.max(1,gap())));
    else w.orbit((e.clientX-old.clientX)*.006,(e.clientY-old.clientY)*.006);
    redraw();
  };
  canvas.onwheel=e=>{e.preventDefault(); w.zoom(Math.max(-.2,Math.min(.2,e.deltaY*.002)));redraw();};
  new ResizeObserver(redraw).observe(canvas);
  select(id);
  w.frame(0,canvas.clientWidth/canvas.clientHeight);
  await gpu.warmup();
  $('#loading').hidden=true;
  requestAnimationFrame(animate);
}
start().catch(fail);
