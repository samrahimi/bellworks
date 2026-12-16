import {checkImage} from './projects.js';
import { strings } from './bridge.js';

const KiB = 1024;
const $ = (node, selector) => node.querySelector(selector);
function check(ok, reason) {
  if (!ok) throw new Error(reason);
}

function dialog(title, body) {
  const d = document.createElement('dialog');
  d.className = 'custom-part';
  d.innerHTML = '<h2></h2>' + body;
  $(d, 'h2').textContent = title;
  d.addEventListener('close', () => d.remove());
  d.onkeydown = d.onkeyup = e => e.stopPropagation();
  document.body.append(d);
  d.showModal();
  return d;
}

function report(error) {
  if (error.name === 'AbortError') return;
  const d = dialog('Check the part', '<p></p><form method="dialog"><button>Close</button></form>');
  $(d, 'p').textContent = error.message;
}

// The browser keeps copies so projects work after the source folder moves.
// Store the source, not a runtime-dependent mesh or a decoded GPU texture.
async function libraryDB() {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open('bellworks-custom-parts', 1);
    request.onupgradeneeded = () => request.result.createObjectStore('parts', {keyPath:'id'});
    request.onerror = () => reject(request.error);
    request.onsuccess = () => resolve(request.result);
  });
}

async function records(parts, remove) {
  const db = await libraryDB();
  try {
    return await new Promise((resolve, reject) => {
      const tx = db.transaction('parts', parts || remove ? 'readwrite' : 'readonly');
      const store = tx.objectStore('parts');
      const result = parts || remove ? null : store.getAll();
      if (parts) for (const part of parts) store.put(part);
      if (remove) store.delete(remove);
      tx.oncomplete = () => resolve(result?.result);
      tx.onabort = () => reject(tx.error);
    });
  } finally { db.close(); }
}

function choose(accept, folder = false) {
  return new Promise(resolve => {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = accept;
    input.webkitdirectory = folder;
    input.onchange = () => resolve([...input.files]);
    input.oncancel = () => resolve([]);
    input.click();
  });
}

async function plain(file, limit) {
  check(file && file.size && file.size <= limit, 'Expected a nonempty file up to ' + limit / KiB + ' KiB');
  const text = new TextDecoder('utf-8', {fatal:true}).decode(await file.arrayBuffer());
  check(!text.includes('\0'), 'Save the file as plain UTF-8 text');
  return text;
}

async function readFolder(files) {
  const script = files.get('part.bell');
  if (script) {
    check(!files.has('part.json'), 'Use either part.json or part.bell in each folder');
    return {source:await plain(script, 64 * KiB)};
  }
  check(files.has('part.json'), 'Choose a folder containing part.json or part.bell');
  const manifest = JSON.parse(await plain(files.get('part.json'), 256 * KiB));
  check(manifest && typeof manifest === 'object' && !Array.isArray(manifest), 'Expected a JSON object in part.json');
  const asset = (name, extension) => {
    check(typeof name === 'string' && !/[\\/\x00-\x1f]/.test(name) && extension.test(name),
      'Use local OBJ and PNG or JPEG filenames');
    check(files.has(name), 'Missing file ' + name);
    return files.get(name);
  };
  const source = await plain(asset(manifest.mesh, /\.obj$/i), 4096 * KiB);
  const texture = manifest.texture === undefined ? null : asset(manifest.texture, /\.(jpe?g|png)$/i);
  check(!texture || texture.size > 0 && texture.size <= 8192 * KiB, 'Use a texture up to 8 MiB');
  // Snapshot actual bytes before the original file can move or change.
  return {manifest, source, texture:texture && new Blob([await texture.arrayBuffer()], {type:texture.type})};
}

async function bundledPart() {
  const files = new Map();
  await Promise.all(['part.json', 'bridge.obj', 'enamel.png'].map(async name => {
    const file = await fetch('./TideBridge/' + name);
    check(file.ok, 'Missing Tide bridge asset ' + name);
    files.set(name, await file.blob());
  }));
  return readFolder(files);
}

async function scan(dir) {
  const files = new Map(), children = [];
  for await (const item of dir.values()) {
    if (item.name.startsWith('.')) continue;
    if (item.kind === 'directory') children.push(item);
    else if (/\.(bell|json|obj|png|jpe?g)$/i.test(item.name)) files.set(item.name, await item.getFile());
  }
  return {files, children};
}

function isPart(files) { return files.has('part.bell') || files.has('part.json'); }

async function readDirectory(dir) {
  const {files, children} = await scan(dir);
  if (isPart(files)) return [await readFolder(files)];
  const parts = [];
  for (const sub of children.sort((a,b) => a.name.localeCompare(b.name))) {
    const {files} = await scan(sub);
    if (isPart(files)) parts.push(await readFolder(files));
    check(parts.length < 32, 'Choose at most 31 user parts');
  }
  return parts;
}

async function fallbackDirectory() {
  const files = await choose('', true);
  if (!files.length) return null;
  const groups = new Map();
  for (const file of files) {
    const path = file.webkitRelativePath.split('/');
    if (path.length > 3 || path.some(p => p.startsWith('.'))) continue;
    const folder = path.slice(0, -1).join('/');
    if (!groups.has(folder)) groups.set(folder, new Map());
    groups.get(folder).set(file.name, file);
  }
  return Promise.all([...groups.values()].filter(isPart).map(readFolder));
}

async function decodeTexture(file) {
  const data = new Uint8Array(await file.arrayBuffer());
  checkImage(data, 2048);
  const image = await createImageBitmap(file);
  try {
    const {width, height} = image;
    check(width <= 2048 && height <= 2048, 'Textures must fit within 2048 × 2048');
    const ctx = new OffscreenCanvas(width, height).getContext('2d');
    ctx.drawImage(image, 0, 0);
    return {width, height, rgba:new Uint8Array(ctx.getImageData(0, 0, width, height).data.buffer)};
  } finally { image.close(); }
}

function preview(canvas, model, points, top) {
  const ctx = canvas.getContext('2d');
  const {low, high, radius, triangles} = model;
  const y = top ? 2 : 1;
  const mid = low.map((v,i) => (v + high[i]) / 2);
  const extent = i => Math.max(.01, (high[i] - low[i])/2, ...points.map(p => Math.abs(p[i]-mid[i]) + radius));
  const scale = Math.min(139/extent(0), 63/extent(y));
  const at = p => [150 + scale*(p[0]-mid[0]), 72 + (top ? 1 : -1)*scale*(p[y]-mid[y])];
  ctx.setTransform(canvas.width/300,0,0,canvas.height/144,0,0);
  ctx.clearRect(0,0,300,144);
  ctx.beginPath();
  for (let i=0; i<triangles.length; i+=3) {
    ctx.moveTo(...at(triangles[i]));
    ctx.lineTo(...at(triangles[i+1]));
    ctx.lineTo(...at(triangles[i+2]));
    ctx.closePath();
  }
  ctx.strokeStyle = '#bccbd990';
  ctx.lineWidth = .7;
  ctx.stroke();
  if (!points.length) return;
  ctx.beginPath();
  ctx.moveTo(...at(points[0]));
  for (const p of points.slice(1)) ctx.lineTo(...at(p));
  ctx.lineJoin = ctx.lineCap = 'round';
  ctx.strokeStyle = '#20f8d438';
  ctx.lineWidth = scale * radius * 2;
  ctx.stroke();
  ctx.strokeStyle = '#20f8d4';
  ctx.lineWidth = 1.7;
  ctx.stroke();
  for (const i of [0,-1]) {
    ctx.beginPath();
    ctx.arc(...at(points.at(i)), 4, 0, Math.PI * 2);
    ctx.fillStyle = i ? '#ffad40' : '#4bee8e';
    ctx.fill();
  }
}

function wizard(name, model, sockets, save) {
  const d = dialog('Set the marble path', `
    <form>
      <p>Place the marble centre at each socket. Add points along bends.
         The shaded band shows the marble’s width.</p>
      <div class="pair">
        <label>Part name<input name="part" maxlength="24" required autofocus></label>
        <label>Exit heading<select name="turn"><option>+X · Straight</option>
          <option>+Z · Right</option><option>−X · Back</option><option>−Z · Left</option></select></label>
        <div>Top view · X and Z<canvas width="600" height="288"></canvas></div>
        <div>Side view · X and Y<canvas width="600" height="288"></canvas></div>
        <label>Guide points · X Y Z<textarea name="guide" maxlength="65536" rows="6" spellcheck="false"></textarea></label>
        <div><span class="inlet">● Inlet</span> &nbsp; <span class="outlet">● Outlet</span>
          <p>Start in +X. Enter one point per line, 0.325 units above a flat deck.
             The outlet snaps to the nearest half unit relative to the inlet.</p></div>
      </div>
      <output aria-live="polite"></output>
      <div class="actions"><button type="button">Cancel</button><button type="submit">Add to library</button></div>
    </form>`);
  const form = $(d,'form'), {part, turn, guide} = form.elements;
  const [top, side] = d.querySelectorAll('canvas');
  const status = $(d,'output'), add = $(d,'button[type=submit]');
  part.value = name.slice(0,24);
  guide.value = model.guide.trimEnd();
  const update = () => {
    let points = [];
    try {
      const result = sockets(guide.value);
      points = result.points;
      status.textContent = 'Snapped exit   ' + result.path.at(-1).join('   ') + '   from the inlet';
      status.className = '';
      add.disabled = false;
    } catch (e) {
      status.textContent = e.message;
      status.className = 'error';
      add.disabled = true;
    }
    preview(top, model, points, true);
    preview(side, model, points, false);
  };
  $(d,'button[type=button]').onclick = () => d.close();
  form.oninput = update;
  update();
  form.onsubmit = async e => {
    e.preventDefault();
    if (add.disabled) return;
    add.disabled = true;
    try {
      const {path,origin} = sockets(guide.value);
      await save({version:1, id:'custom.' + crypto.randomUUID(), name:part.value.trim(),
                  mesh:'model.obj', path, origin, turn:turn.selectedIndex});
      d.close();
    } catch (error) {
      status.className = 'error';
      status.textContent = error.message;
      add.disabled = false;
    }
  };
}

export function createCustom(w, notify, refresh) {
  const {send, read, bytes} = strings(w);
  const style = document.createElement('link');
  style.rel = 'stylesheet';
  style.href = new URL('custom.css',import.meta.url);
  document.head.append(style);

  function result(ptr) {
    const data = JSON.parse(read(ptr));
    if (data.error) throw new Error(data.error);
    return data;
  }

  async function stage(item) {
    const {manifest,source,texture} = item;
    const image = texture && await decodeTexture(texture);
    const add = ptr => send(manifest ? JSON.stringify(manifest) : '', m =>
      send(source, s => result(w.stagePart(m, s, ptr, image?.width || 0, image?.height || 0))));
    const {id,name} = image ? bytes(image.rgba, add) : add(0);
    check(name.trim() && name.length <= 24 && !/\p{Cc}/u.test(name), 'Use a one-line name of up to 24 characters');
    return {...item,id,name};
  }

  let busy = false;
  let lastDirectory;
  async function install(items, {restore = false, remove, recover = false} = {}) {
    check(!busy, 'Please wait for the previous import to finish');
    check(items.length, 'Choose a folder containing part.bell or part.json and its assets');
    check(items.length <= 32, 'The library supports up to 32 custom types including Tide bridge');
    busy = true;
    try {
      w.startParts(Number(!restore));
      const parts = [];
      for (const item of items) {
        try {
          const part = await stage(item);
          check(!parts.some(other => other.id === part.id), 'Duplicate ID ' + part.id);
          parts.push(part);
        } catch (e) {
          // Preserve malformed imported files in storage for recovery. Never
          // let one damaged entry prevent opening the workshop at startup.
          if (!recover || !item.id) throw e;
          notify('Skipped ' + item.name + ' · ' + e.message);
        }
      }
      const apply = commit => send(restore ? '' : parts[0].id, id => result(w.applyParts(commit, id)));
      if (!restore || remove) {
        apply(0);
        if (remove) await records(null, remove);
        else await records(parts);
      }
      apply(1);
      if (!restore) {
        refresh();
        notify(parts.length === 1 ? 'Loaded ' + parts[0].name + ' in Custom' : 'Loaded ' + parts.length + ' parts');
      }
    } finally {
      w.discardParts();
      busy = false;
    }
  }

  async function restore(recover = false) {
    const bundled = await bundledPart();
    let stored = [];
    try {
      stored = await records();
    } catch (e) {
      if (!recover) throw e;
      notify('Custom storage unavailable · ' + e.message);
    }
    await install([bundled, ...stored], {restore:true, recover});
  }

  async function folder() {
    if (window.showDirectoryPicker) {
      const dir = await window.showDirectoryPicker({id:'bellworks-parts', mode:'read'});
      await install(await readDirectory(dir));
      lastDirectory = dir;
    } else {
      const parts = await fallbackDirectory();
      if (parts) await install(parts);
    }
  }

  async function reload() {
    if (lastDirectory) {
      const access = await lastDirectory.requestPermission({mode:'read'});
      check(access === 'granted', 'Choose the parts folder again to restore access');
      await install(await readDirectory(lastDirectory));
    } else {
      await restore();
      refresh();
      notify('Parts reloaded · choose a folder to import changes');
    }
  }

  async function importOBJ() {
    const [file] = await choose('.obj');
    if (!file) return;
    const source = await plain(file, 4096 * KiB);
    const model = send(source, ptr => result(w.inspectOBJ(ptr)));
    const sockets = text => send(text, ptr => result(w.guideSockets(ptr)));
    wizard(file.name.replace(/\.obj$/i,''), model, sockets, manifest => install([{source, manifest}]));
  }

  // A project only contains IDs. Export matching sources separately in the
  // same format as the Mac library, including the wizard-generated manifest.
  async function library(d) {
    const list = $(d, '.library');
    const items = await records();
    if (!items.length || !d.open) return;
    const links = [];
    d.addEventListener('close', () => links.forEach(url => URL.revokeObjectURL(url)));
    for (const item of items) {
      const row = document.createElement('div');
      row.className = 'part-row';
      const name = document.createElement('strong');
      name.textContent = item.name;
      name.title = item.id;
      row.append(name);
      const link = (filename, data) => {
        const a = document.createElement('a');
        a.href = URL.createObjectURL(data instanceof Blob ? data : new Blob([data]));
        links.push(a.href);
        a.textContent = a.download = filename;
        row.append(a);
      };
      if (item.manifest) {
        link('part.json', JSON.stringify(item.manifest, null, 2));
        link(item.manifest.mesh, item.source);
        if (item.texture) link(item.manifest.texture, item.texture);
      } else {
        link('part.bell', item.source);
      }
      const remove = document.createElement('button');
      remove.textContent = 'Remove';
      remove.onclick = async () => {
        if (!confirm('Remove ' + item.name + ' from this browser? Save the source files first if other projects need this part.')) return;
        try {
          const kept = (await records()).filter(r => r.id !== item.id);
          await install([await bundledPart(), ...kept], {restore:true, remove:item.id});
          row.remove();
          list.hidden = !list.querySelector('.part-row');
          refresh();
          notify('Removed ' + item.name);
        } catch (e) { report(e); }
      };
      row.append(remove);
      list.append(row);
    }
    list.hidden = false;
  }

  async function guide() {
    const d = dialog('Custom parts', `
      <p>Use <b>Parts folder</b> to read a part directory or a collection of subfolders.
         This browser saves copies locally. Reload reads the last folder opened in this tab.
         After reopening Bellworks, select the folder again to pick up changes.</p>
      <div class="actions"><a href="./TideBridge/bridge.obj" download>Sample OBJ</a>
        <button type="button">Open .bell file</button><form method="dialog"><button>Close</button></form></div>
      <details class="library" hidden>
        <summary>Saved parts and downloads</summary>
        <p>To share a part, download its files into one folder. A saved project only references the part ID.</p>
      </details>
      <pre>Loading guide…</pre>`);
    library(d).catch(e => notify(e.message));
    $(d,'button[type=button]').onclick = async () => {
      try {
        const [file] = await choose('.bell');
        if (file) {
          await install([{source:await plain(file,64*KiB)}]);
          d.close();
        }
      } catch (e) { report(e); }
    };
    const doc = await fetch('./CUSTOM_PARTS.md');
    $(d,'pre').textContent = doc.ok ? await doc.text() : 'Could not load the guide.';
  }

  const safe = action => () => action().catch(report);
  return {init:() => restore(true), folder:safe(folder), reload:safe(reload), guide:safe(guide), importOBJ:safe(importOBJ)};
}
