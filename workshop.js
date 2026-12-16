// Only presentation lives here. The Mac editor supplies the hit boxes, visible
// actions, geometry, parameter values and enabled states for each configuration.
const icons = {
  New:'M12 4v16M4 12h16', Open:'M3 19V5h7l2 3h9v3M3 19l3-8h16l-3 8Z',
  Save:'M12 2v13m-5-5 5 5 5-5M4 14v6h16v-6',
  Undo:'M9 5 3 11l6 6M3 11h10q8 0 8 8', Redo:'m15 5 6 6-6 6m6-6h-10q-8 0-8 8',
  Example:'m12 3 10 5-10 5L2 8ZM2 12l10 5 10-5M2 16l10 5 10-5',
  Top:'M3 3h18v18H3ZM9 3v18M15 3v18M3 9h18M3 15h18',
  View:'M2 11 12 3l10 8M5 9v11h5v-6h4v6h5V9', Help:'M8 8a4 4 0 1 1 7 3c-2 2-3 1-3 4m0 4v.1',
  Test:'M6 3 21 12 6 21Z', Setup:'M3 6h6m4 0h8M3 12h12m4 0h2M3 18h2m4 0h12M10 4v4m7 2v4M7 16v4',
  plus:'M4 12h16M12 4v16', minus:'M4 12h16', Prev:'M15 5 8 12l7 7', Next:'m9 5 7 7-7 7',
  Check:'M4 6h11a4 4 0 1 1 0 8H6m3-3-4 3 4 3M2 6a1.5 1.5 0 1 0 3 0 1.5 1.5 0 1 0-3 0',
  Decal:'M3 4h18v16H3ZM3 17l6-6 5 5 3-3 4 4M15 8h1', close:'m6 6 12 12M18 6 6 18',
  Rotate:'M20 10a8 8 0 1 0 0 6M20 4v6h-6', Duplicate:'M8 8h13v13H8ZM4 15H3V3h12v1m-4 10h7m-3.5-3.5v7',
  Delete:'M3 6h18M6 6l1 15h10l1-15M9 5V3h6v2m-5 5v7m4-7v7',
  Guide:'M12 6Q7 3 2 5v14q5-2 10 1 5-3 10-1V5q-5-2-10 1v14',
  Reload:'M20 10a8 8 0 1 0 0 6M20 4v6h-6', Folder:'M3 19V5h7l2 3h9v3M3 19l3-8h16l-3 8Z'
};
const tips = {New:'Blank table · Undo restores the previous layout',Open:'Open a .bellworks project',
  Save:'Download a .bellworks project',Undo:'Undo · Z',Redo:'Redo · Y',Example:'Open an editable example',
  Classic:'Play the original machine',Top:'Top view · T',View:'Frame the table · C',Help:'Building tips',Test:'Test run · Space',
  Setup:'Marbles and release interval',Check:'Check connections and preview jumps · K',Decal:'Fit an image to the base',
  RemoveDecal:'Remove decal',Rotate:'Rotate · Q / E',Group:'Group or ungroup · G',Duplicate:'Duplicate the selection · V to repeat',
  Delete:'Remove selection · Delete',Checkpoint:'Test from this inlet · P',Swap:'Replace and reconnect following pieces',
  Prev:'Previous parts',Next:'Next parts',Folder:'Load a parts folder',Reload:'Reload custom parts',Guide:'Custom part guide and library'};
const tabs = ['Rails','Turns','Action','Custom'];
const fmt = x => String(+x.toFixed(2));
const $ = s => document.querySelector(s);
function element(tag, cls, text) {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (text != null) e.textContent = text;
  return e;
}
function pos(el,x,y,w,h) {
  Object.assign(el.style,{left:x+'px',top:y+'px',width:w?w+'px':'',height:h?h+'px':''});
  // Shelf controls share the shelf's left edge. The inspector is below the scene.
  if (x < 346) el.classList.add('dock-left');
  else if (y >= 793) el.classList.add('dock-bottom');
  return el;
}
function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg','svg');
  svg.setAttribute('viewBox','0 0 24 24');
  svg.setAttribute('aria-hidden','true');
  const path = document.createElementNS(svg.namespaceURI,'path');
  path.setAttribute('d',icons[name]);
  if (name === 'Test') path.setAttribute('fill','currentColor');
  svg.append(path);
  return svg;
}

export function workshop(gpu) {
  const root = $('#studio'), images = new Map();
  const title = $('main h1').cloneNode(true);
  title.append(element('em',null,'Studio'));
  function tile(b,t,s) {
    b.dataset.id = t.id;
    b.title = t.id === 'start' ? 'One start gate per table' : t.id === 'loop' ? 'Add a booster before the loop' :
      t.title + '  ·  ' + t.exit.map((v,i)=>'Δ'+'XYZ'[i]+' '+fmt(v)).join('   ');
    let preview = images.get(t.value);
    if (!preview) {
      const bitmap = gpu.thumbnail(t.value);
      preview = element('canvas');
      preview.width = bitmap.width;
      preview.height = bitmap.height;
      const renderer = bitmap instanceof ImageBitmap && preview.getContext('bitmaprenderer');
      if (renderer) renderer.transferFromImageBitmap(bitmap);
      else {
        preview.getContext('2d').drawImage(bitmap,0,0);
        bitmap.close?.();
      }
      images.set(t.value,preview);
    }
    b.append(preview,element('span',null,t.title));
    if (s.placing && s.piece.type === t.value) b.classList.add('picked');
  }
  function button(t,s) {
    const {name:n,value:v} = t;
    const b = pos(element('button',t.h<47?'compact':''),t.x,t.y,t.w,t.h);
    if (['Top','View','Help','Test','Setup','Count','Interval'].includes(n)) b.classList.add('dock-right');
    b.dataset.tool = n;
    b.dataset.value = v;
    if (n === 'Tile') { tile(b,t,s); return b; }
    const labels = {New:'New',Open:'Open',Save:'Save',Example:'Examples',Classic:'Classic',Tab:tabs[v],
      Starter:'Clockwork lift',JumpDemo:'Six-unit jump',Test:s.marbles>1?'Test × '+s.marbles:'Test run',
      Check:s.finding?'Close check':'Check track',Decal:s.decal?'Replace':'Add decal',Swap:'Swap',
      Group:s.group?'Ungroup':'Group',Checkpoint:'Start here',Cancel:'Cancel',Import:'Import OBJ'};
    const selected = {Tab:v===s.tab,Group:s.group,Check:s.finding,Setup:s.setup||s.marbles>1,Example:s.examples,Top:s.overhead};
    const disabled = {Undo:!s.undo,Redo:!s.redo,Group:!s.multiple,Prev:!s.page,Next:s.page>=s.pages-1,
      Count:v<0?s.marbles<=1:s.marbles>=8,Interval:v<0?s.interval<=s.minimum:s.interval>=15,
      Width:v<0?s.width<=8:s.width>=64,Depth:v<0?s.depth<=8:s.depth>=64};
    let glyph = icons[n] ? n : '', tip = tips[n];
    if (n === 'RemoveDecal') glyph = 'close';
    if (n === 'Finding') {
      glyph = !v?'close':v<0?'Prev':'Next';
      tip = !v?'Close check':v<0?'Previous finding':'Next finding';
    }
    if (['Count','Interval','Width','Depth','Height','Parameter'].includes(n)) {
      glyph = v<0?'minus':'plus';
      const param = n==='Parameter' && s.piece.params[Math.abs(v)-1];
      if (param) disabled[n] = v<0?param.value<=param.low:param.value>=param.high;
      tip = (v<0?'Decrease ':'Increase ')+(param?param.label:n==='Count'?'marbles':n).toLowerCase();
    }
    if (n === 'SetValue') tip = 'Set '+(v?s.piece.params[v-1].label:'height');
    if (n === 'Group' && !s.multiple) tip = 'Shift-click or Command-click to select more pieces';
    if (selected[n]) b.classList.add('picked');
    b.disabled = !!disabled[n];
    if (glyph) b.append(icon(glyph));
    if (labels[n]) b.append(labels[n]);
    if (tip) b.title = tip;
    b.setAttribute('aria-label',labels[n] || tip?.split(' · ')[0] || n);
    return b;
  }

  function display(s) {
    const list = document.createDocumentFragment();
    const add = (...args) => list.append(...args);
    const shelf = element('div','panel shelf');
    shelf.append(element('strong',null,'Parts'),element('div','tabs'),element('div','base','Base'));
    if (s.pages<=1) shelf.append(element('span',null,s.count+' placed'));
    for (const [k,label] of ['Width','Depth'].entries()) {
      const d = element('div','dim',label);
      d.style.left=(14+k*154)+'px';
      d.append(element('b',null,s[label.toLowerCase()]));
      shelf.append(d);
    }
    add(title,shelf);
    if (s.tab === 3 && s.targets.filter(t=>t.name==='Tile').length<=2) {
      const hint = element('div','library-tip');
      hint.append(element('strong',null,'Custom parts'),'Import an OBJ or load a folder with part.json or part.bell. Open the guide for details.');
      add(hint);
    }
    if (s.piece) {
      const p = s.piece;
      const heading = s.multiple && !s.placing ? (s.group?'Group · '+p.selection:p.selection+' selected') : p.name;
      const info = pos(element('div','piece-title'),p.left+7,808,171);
      info.append(element('b',null,heading),element('small',null,'X '+fmt(p.x)+'　Z '+fmt(p.z)+'　'+p.dir+'°'));
      add(pos(element('div','panel'),p.left,793,p.width,73),info);
      for (const [k,param] of [{label:'Height',value:p.y},...p.params].entries()) {
        const field = pos(element('div','field'),p.left+286+k*178,806,88);
        field.append(element('span',null,param.label),element('b',null,fmt(param.value)));
        add(field);
      }
    } else {
      add(element('div','hint',!s.count?'Start with a gate, then click parts to extend the track.':s.outlet>=0?
        'Click a part to extend the green outlet, or drag it anywhere.':'Select a piece to edit　·　Shift-click or Command-click to select more'));
    }
    if (s.examples) add(pos(element('div','panel'),797,90,247,117));
    if (s.setup) {
      const panel = element('div','panel setup');
      panel.append(element('h2',null,'Timed releases'));
      for (const [k,v] of [['Marbles',s.marbles],['Interval',s.interval+' s']]) {
        const row = element('div',null,k);
        row.append(element('b',null,v)); panel.append(row);
      }
      panel.append(element('p',null,s.minimum>1?'Mechanism reset needs at least '+s.minimum+' s':'Choose up to 8 marbles, then click Test run'));
      add(panel);
    }
    if (s.finding) {
      const f=s.finding;
      const box=pos(element('div','panel finding'),595,93,716,58);
      const id=element('strong',null,f.index+'/'+f.count);
      id.style.color=f.ok?'var(--mint)':'var(--accent)';
      if (f.count===1) box.style.paddingRight='68px';
      box.append(id,element('span',null,f.message));
      add(box);
    }
    for (const t of s.targets) add(button(t,s));
    if (s.hint) add(element('div','panel note',s.hint));
    root.replaceChildren(list);
  }
  return {display,clear:()=>images.clear()};
}

export function inputValue(spec,apply) {
  const modal = $('#number'), field = modal.querySelector('input');
  modal.querySelector('h2').textContent = spec.label;
  modal.querySelector('p').textContent = 'Choose a value from '+fmt(spec.low)+' to '+fmt(spec.high)+' in steps of '+fmt(spec.step)+'.';
  Object.assign(field,{min:fmt(spec.low), max:fmt(spec.high), step:fmt(spec.step), value:fmt(spec.value)});
  modal.querySelector('button').onclick = ()=>modal.close();
  modal.querySelector('form').onsubmit = e => {
    e.preventDefault();
    if (apply(field.valueAsNumber)) modal.close();
  };
  modal.showModal();
  field.focus(); field.select();
}

export function graph(w, redraw) {
  const panel=$('#telemetry'), plot=$('#plot'), ctx=plot.getContext('2d');
  let fraction=0;
  function seek(f,resume=false) { w.scrub(Math.max(0,Math.min(1,f)),resume); redraw(); }
  function move(e) {
    const bounds=plot.getBoundingClientRect();
    seek((e.clientX-bounds.left)/bounds.width);
  }
  plot.onpointerdown=e=>{plot.setPointerCapture(e.pointerId);move(e);};
  plot.onpointermove=e=>{if(plot.hasPointerCapture(e.pointerId)) move(e);};
  plot.onkeydown=e=>{
    if (e.key!=='ArrowLeft' && e.key!=='ArrowRight') return;
    e.preventDefault(); e.stopPropagation();
    seek(fraction + (e.key==='ArrowRight'?.01:-.01));
  };
  $('#replay').onclick=()=>seek(0,true);
  return function update(test) {
    const ptr = test?w.telemetry():0;
    const v = ptr && new Float32Array(w.memory.buffer,ptr,483);
    panel.hidden = !v || !v[0];
    if (panel.hidden) return;
    const [n,ball,total,speed,first,current,last,color] = v;
    $('#ball').textContent='Ball '+ball+' / '+total;
    $('#ball').style.setProperty('--ball','#'+color.toString(16).padStart(6,'0'));
    $('#velocity').textContent=speed.toFixed(2)+' u/s';
    $('#clock').textContent=(current/120).toFixed(2)+(current<last?' / '+(last/120).toFixed(2):'')+' s';
    fraction=(current-first)/Math.max(1,last-first);
    plot.setAttribute('aria-valuenow',Math.round(fraction*100));
    const x=plot.width*fraction;
    ctx.clearRect(0,0,plot.width,plot.height);
    ctx.beginPath();
    for (let i=0;i<n;i++) ctx.lineTo(i*plot.width/Math.max(1,n-1),47-Math.min(42,v[i+8]*2.7));
    const fill=ctx.createLinearGradient(0,0,plot.width,0);
    fill.addColorStop(fraction,'#70e6cc'); fill.addColorStop(fraction,'#627e94');
    ctx.strokeStyle=fill;ctx.lineWidth=3;ctx.stroke();
    ctx.fillStyle='#ffbe55';ctx.fillRect(x-2.5,0,5,52);
  };
}
