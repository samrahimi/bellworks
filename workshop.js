// Only presentation lives here. The Mac editor supplies the hit boxes, visible
// actions, geometry, parameter values and enabled states for each configuration.
const icons = {
  fold:'M4 5v14M19 5l-7 7 7 7',
  menu:'M3 6h18M3 12h18M3 18h18', up:'m5 15 7-7 7 7', down:'m5 9 7 7 7-7',
  more:'M5 12h.1m6.9 0h.1m6.9 0h.1', base:'m2 10 10-6 10 6-10 6ZM2 14l10 6 10-6',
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

export function workshop(gpu,selectTool) {
  const root = $('#studio'), images = new Map();
  const title = $('main h1').cloneNode(true);
  title.append(element('em',null,'Studio'));
  function tile(b,t,s) {
    b.dataset.id = t.id;
    b.setAttribute('aria-label',t.title);
    b.title = t.id === 'start' ? 'Start gates take turns in placement order' : t.id === 'loop' ? 'Add a booster before the loop' :
      t.id === 'accumulator' ? 'Two inlets, one synapse. Impacts add up until the sum exceeds the threshold.' :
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
    b.append(preview,element('span',null,t.id==='branch'?'Branch':t.title));
    if (s.placing && s.piece.type === t.value) b.classList.add('picked');
  }
  function button(t,s) {
    const {name:n,value:v} = t;
    const b = element('button');
    b.type = 'button';
    // The engine identifies a command by its original logical hit box.
    b.dataset.x = t.x+t.w/2;
    b.dataset.y = t.y+t.h/2;
    b.dataset.tool = n;
    b.dataset.value = v;
    if (n === 'Tile') { tile(b,t,s); return b; }
    const labels = {New:'New',Open:'Open',Save:'Save',Example:'Examples',Classic:'Classic',Tab:tabs[v],
      Starter:'Clockwork lift',JumpDemo:'Six-unit jump',Test:s.marbles>1?'Test × '+s.marbles:'Test run',
      Check:s.finding?'Close check':'Check track',Decal:s.decal?'Replace':'Add decal',Swap:'Swap',
      Group:s.group?'Ungroup':'Group',Checkpoint:'Start here',Cancel:'Cancel',Import:'Import OBJ'};
    const selected = {Tab:v===s.tab,Group:s.group,Check:s.finding,Setup:s.setup||s.marbles>1,Example:s.examples,Top:s.overhead};
    const disabled = {Undo:!s.undo,Redo:!s.redo,Group:!s.multiple,Prev:!s.page,Next:s.page>=s.pages-1,
      Count:v<0?s.marbles<=Math.max(1,s.gates):s.marbles>=8,Interval:v<0?s.interval<=s.minimum:s.interval>=15,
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
    if (labels[n]) b.append(element('span',null,labels[n]));
    const captions = {Top:'Top view',View:'Frame table',Help:'Building tips',Duplicate:'Duplicate',
      Delete:'Delete',Guide:'Guide',Folder:'Load folder',Reload:'Reload'};
    if (captions[n]) b.append(element('span','menu-caption',captions[n]));
    if (tip) b.title = tip;
    b.setAttribute('aria-label',labels[n] || tip?.split(' · ')[0] || n);
    return b;
  }

  // Keep panel visibility in the browser. A test run, selection change or
  // rotation must never reopen a panel the user deliberately put away.
  const visible = {toolbar:true,parts:true,properties:true};
  let state, menu='', slice=0, lastTab=-1, previousPage=0;
  function control(glyph,label,caption='') {
    const b=element('button');
    b.type='button';
    b.title=label;
    b.setAttribute('aria-label',label);
    if (glyph) b.append(icon(glyph));
    if (caption) b.append(element('span',null,caption));
    return b;
  }
  function fold(name) {
    const open=visible[name];
    const glyph={toolbar:['down','up'],parts:['Next','fold'],properties:['up','down']}[name][+open];
    const b=control(glyph,(open?'Hide ':'Show ')+name,open?'':{toolbar:'Toolbar',parts:'Parts',properties:'Properties'}[name]);
    b.className=open?'collapse':'restore';
    b.dataset.panel=name;
    b.setAttribute('aria-controls','studio-'+name);
    b.setAttribute('aria-expanded',String(open));
    return b;
  }
  function menuButton(name,glyph,label,caption) {
    const b=control(glyph,label,caption);
    b.dataset.menu=name;
    b.setAttribute('aria-expanded',String(menu===name));
    if (menu===name) b.classList.add('picked');
    return b;
  }
  function group(cls,...children) {
    const row=element('div',cls);
    row.append(...children.filter(Boolean));
    return row;
  }
  function popup(name,title,...content) {
    const box=group('panel popover '+name, ...content);
    const close=control('close','Close '+title);
    close.dataset.close='';
    box.prepend(group('popover-title',element('strong',null,title),close));
    box.setAttribute('role','group');
    box.setAttribute('aria-label',title);
    return box;
  }
  function tool(name,value) {
    const t=state.targets.find(t=>t.name===name && (value===undefined || t.value===value));
    return t && button(t,state);
  }
  function stepper(name,label,value,step=1,edit) {
    const center=edit || element('div');
    center.classList.add('field');
    center.append(element('span',null,label),element('b',null,fmt(value)));
    const row=group('stepper',tool(name,-step),center,tool(name,step));
    row.setAttribute('role','group');
    row.setAttribute('aria-label',label);
    return row;
  }

  function toolbar(layout) {
    const bar=group('toolbar');
    const {mini,compact}=layout;
    if (compact) bar.append(menuButton('project','menu','Project menu'));
    bar.append(title);
    if (!compact) bar.append(group('cluster',tool('New'),tool('Open'),tool('Save')));
    bar.append(group('cluster',tool('Undo'),tool('Redo')));
    if (!compact) bar.append(group('cluster',tool('Example'),tool('Classic')));
    if (!mini) bar.append(group('cluster',tool('Top'),tool('View'),!compact && tool('Help')));
    const test=tool('Test');
    if (mini) test.querySelector('span').textContent=state.marbles>1?'× '+state.marbles:'Test';
    bar.append(group('cluster run-tools',test,tool('Setup')),fold('toolbar'));
    return bar;
  }
  function shelfActions() {
    return [
      state.tab===3?menuButton('imports','Folder','Manage parts','Manage'):tool('Check'),
      menuButton('base-settings','base','Base settings','Base')
    ];
  }
  function projectMenu({mini,short}) {
    const install=control('Save','Install Bellworks','Install Bellworks');
    install.dataset.install='';
    const list=group('menu-list',tool('New'),tool('Open'),tool('Save'),tool('Example'),tool('Classic'),
      mini && tool('Top'),mini && tool('View'),tool('Help'),...(short?shelfActions():[]),install);
    return popup('project','Bellworks Studio',list);
  }

  function baseControls() {
    return group('base',group('dimensions',
      stepper('Width','Width',state.width,2),stepper('Depth','Depth',state.depth,2)),
      group('decal-row',tool('Decal'),tool('RemoveDecal')));
  }
  function shelf({small,short,pageSize}) {
    const s=state;
    const options=s.targets.filter(t=>t.name==='Tile');
    // The engine pages the library in groups of eight. Smaller trays subdivide
    // those groups so that a drag on a tile never competes with scrolling.
    const chunks=Math.max(1,Math.ceil(options.length/pageSize));
    if (lastTab!==s.tab) slice=0;
    else if (previousPage!==s.page) slice=s.page<previousPage?chunks-1:0;
    lastTab=s.tab;
    previousPage=s.page;
    slice=Math.min(slice,chunks-1);
    const heading=group('shelf-title',element('strong',null,'Parts'),element('span','count',s.count+' placed'));
    if (chunks>1 || s.pages>1) {
      for (const direction of [-1,1]) {
        const next=direction>0;
        const b=control(next?'Next':'Prev',next?'Next parts':'Previous parts');
        if (next?slice<chunks-1:slice>0) b.dataset.slice=direction;
        else {
          const original=tool(next?'Next':'Prev');
          if (original) { heading.append(original); continue; }
          b.disabled=true;
        }
        heading.append(b);
      }
    }
    heading.append(fold('parts'));
    const tiles=group('tiles',...options.slice(slice*pageSize,(slice+1)*pageSize).map(t=>button(t,s)));
    const rack=group('panel shelf',heading,group('tabs',...tabs.map((_,i)=>tool('Tab',i))),tiles);
    const custom=s.tab===3;
    if (custom && !small && options.length<=2) {
      const hint=element('div','library-tip','Load a folder with part.json or part.bell, or import an OBJ.');
      hint.prepend(element('strong',null,'Custom parts'));
      tiles.append(hint);
    }
    const imports=()=>group('imports',tool('Import'),tool('Folder'),tool('Reload'),tool('Guide'));
    if (small) {
      if (!short) rack.append(group('shelf-actions',...shelfActions()));
    } else {
      rack.append(custom?imports():tool('Check'),group('base-title',element('strong',null,'Base')),baseControls());
    }
    return rack;
  }

  function inspector({narrow,room}) {
    const s=state, p=s.piece;
    if (!p) {
      const tip=!s.count?'Add a start gate to begin.':s.outlet>=0?
        'Tap a part to extend the green outlet or drag it onto the table.':
        'Select a piece to edit';
      return group('inspector empty',element('div','hint',tip),fold('properties'));
    }
    const heading=s.multiple && !s.placing ? (s.group?'Group · '+p.selection:p.selection+' selected') : p.name;
    const info=group('piece-title',element('b',null,heading),
      element('small',null,'X '+fmt(p.x)+'   Z '+fmt(p.z)+'   '+p.dir+'°'));
    const fields=[{label:'Height',value:p.y},...p.params].map((param,k)=>{
      const row=stepper(k?'Parameter':'Height',param.label,param.value,k||1,tool('SetValue',k));
      if (param.key==='threshold') {
        row.classList.add('threshold');
        row.querySelector('b').append(' N');
      }
      return row;
    });
    const more=menuButton('piece-actions','more','More piece actions');
    const actions=tool('Cancel') || (narrow?more:group('cluster',tool('Swap'),tool('Group'),tool('Duplicate'),tool('Delete'),tool('Checkpoint')));
    const fieldRow=group('fields',...fields);
    const panel=group('panel inspector',info,tool('Rotate'),fieldRow,actions,fold('properties'));
    if (narrow) {
      panel.classList.add('stack');
      if (room<476 && fields.length===3) {
        fieldRow.classList.add('pair');
        const checkpoint=tool('Checkpoint');
        if (checkpoint) fieldRow.append(checkpoint);
      }
    }
    return panel;
  }
  function circuitsLink() {
    const a=element('a','circuits','Logic gates & neural networks ↗');
    a.href='./circuits.html';
    a.target='_blank';
    a.rel='noopener';
    return a;
  }
  function overlays(layout) {
    const s=state;
    if (menu==='project' && layout.compact) return projectMenu(layout);
    if (menu==='base-settings' && layout.small) return popup(menu,'Base',baseControls());
    if (menu==='imports' && layout.small) return popup(menu,'Custom parts',group('menu-list',
      tool('Import'),tool('Folder'),tool('Reload'),tool('Guide')));
    if (menu==='piece-actions' && s.piece && layout.narrow) {
      const items=group('menu-list',tool('Swap'),tool('Group'),tool('Duplicate'),tool('Delete'),
        layout.room>=476 || s.piece.params.length<2 ? tool('Checkpoint') : null);
      return popup(menu,s.piece.name,items);
    }
    if (s.setup && visible.toolbar) {
      const panel=popup('setup','Timed releases',
        group('settings',stepper('Count','Marbles',s.marbles),stepper('Interval','Interval (s)',s.interval)),
        element('p',null,s.gates>1?'The '+s.gates+' gates take turns in placement order.':
          s.minimum>1?'Mechanism reset needs at least '+s.minimum+' s':'Choose up to 8 marbles, then start the run.'));
      return panel;
    }
    if (s.examples && visible.toolbar) return popup('examples','Examples',
      group('menu-list',tool('Starter'),tool('JumpDemo'),circuitsLink()));
  }
  function display(s) {
    state=s;
    if (!root.clientWidth || !root.clientHeight) return;
    const width=root.clientWidth, height=root.clientHeight;
    const tray=width<530 || (width<680 && height>width);
    const small=width<1040 || height<672;
    const compact=width<1250 || height<285, mini=width<550;
    const short=height<285 || (tray && height<620);
    const shelfWidth=tray ? width : small ? Math.min(242,Math.max(222,width*.265)) : Math.min(324,Math.max(300,width*.233));
    const room=width-(visible.parts && !tray?shelfWidth+14:0);
    const pageSize=tray ? (width<350?3:4) : height<345?2:height>=570?8:4;
    const layout={small,short,compact,mini,narrow:room<1080,room,pageSize};
    root.classList.toggle('small',small);
    root.classList.toggle('tray',tray);
    root.classList.toggle('compact',compact);
    root.classList.toggle('mini',mini);
    root.classList.toggle('short',short);
    root.classList.toggle('icon-only',width<705);
    root.classList.toggle('tiny',width<364);
    root.classList.toggle('no-top',!visible.toolbar);
    root.classList.toggle('no-parts',!visible.parts);
    root.style.setProperty('--shelf',shelfWidth+'px');
    root.style.setProperty('--tile-rows',tray?1:pageSize/2);
    root.style.setProperty('--tile-columns',tray?pageSize:2);
    const list=document.createDocumentFragment();
    for (const [name,make] of [['toolbar',toolbar],['parts',shelf],['properties',inspector]]) {
      const panel=visible[name]?make(layout):element('div');
      panel.id='studio-'+name;
      panel.hidden=!visible[name];
      list.append(panel);
      if (panel.hidden) list.append(fold(name));
    }
    const overlay=overlays(layout);
    if (overlay) list.append(overlay);
    if (s.finding && !overlay) {
      const f=s.finding;
      const box=group('panel finding',element('strong',null,f.index+'/'+f.count),
        element('span',null,f.message),tool('Finding',-1),tool('Finding',1),tool('Finding',0));
      box.classList.toggle('ok',!!f.ok);
      list.append(box);
    }
    if (s.hint && !overlay && !s.finding) list.append(element('div','panel note',s.hint));
    root.replaceChildren(list);
  }
  new ResizeObserver(()=>{
    if (state && !root.hidden) { menu=''; display(state); }
  }).observe(root);
  function dismiss() {
    if (!menu) return false;
    menu='';
    display(state);
    return true;
  }
  function activate(b) {
    const data=b.dataset;
    if (data.tool) {
      if (!['Width','Depth','Decal','RemoveDecal'].includes(data.tool)) dismiss();
      return false;
    }
    // The two native menus have their own toggles. Keep their open state
    // in sync when closing one or switching to a browser-only menu.
    if ((state.setup || state.examples) && ('close' in data || data.menu || data.panel==='toolbar'))
      selectTool(tool(state.setup?'Setup':'Example'));
    const focused=b.matches(':focus-visible');
    if (data.menu) menu=menu===data.menu?'':data.menu;
    else if (data.slice) slice+=Number(data.slice);
    else {
      menu='';
      if (data.panel) visible[data.panel]=!visible[data.panel];
      if ('install' in data) window.dispatchEvent(new Event('bellworks-install'));
    }
    display(state);
    const selector=data.panel?'[data-panel="'+data.panel+'"]':data.menu?'[data-menu="'+data.menu+'"]':null;
    if (selector && focused) root.querySelector(selector)?.focus({preventScroll:true});
    return true;
  }
  return {display,activate,dismiss,clear:()=>images.clear()};
}

export function inputValue(spec,apply) {
  const modal = $('#number'), field = modal.querySelector('input');
  const chance=spec.key==='leftChance'||spec.key==='rightChance';
  modal.querySelector('h2').textContent = chance ? spec.label+' probability' :
    spec.key==='threshold' ? 'Firing threshold (N)' : spec.label;
  modal.querySelector('p').textContent = 'Choose a value from '+fmt(spec.low)+' to '+fmt(spec.high)+' in steps of '+fmt(spec.step)+'.';
  if (chance) modal.querySelector('p').textContent = 'Choose 0 to 1 in steps of 0.01. The other path gets the remaining probability.';
  if (spec.key==='threshold') modal.querySelector('p').textContent = spec.accumulates ?
    'Choose 0 to 120 newtons. Both inlets add to one stored total. When it exceeds this value, a new marble comes out and the total resets to zero.' :
    'Choose 0 to 120 newtons. Only hits above this force emit a new marble. The model uses a 1 kg marble and a 0.10 s stopping time.';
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
    const v = ptr && new Float32Array(w.memory.buffer,ptr,485);
    panel.hidden = !v || !v[0];
    if (panel.hidden) return;
    const [n,ball,total,speed,first,current,last,color] = v;
    $('#ball').textContent='Ball '+ball+' / '+total;
    $('#ball').style.setProperty('--ball','#'+color.toString(16).padStart(6,'0'));
    const impact=w.impact();
    $('#velocity').textContent=speed.toFixed(2)+' u/s';
    const sum=v[483]>=0, hit=$('#impact');
    hit.hidden=!sum&&!impact;
    hit.title=sum?'Stored charge / threshold':'Last synapse impact';
    if (!hit.hidden) hit.textContent=sum?'Σ '+v[483].toFixed(1)+' / '+v[484]+' N':impact.toFixed(1)+' N';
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
