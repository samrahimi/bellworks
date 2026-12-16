import {strings} from './bridge.js';

const MiB = 1024 * 1024;

function choose(accept) {
  return new Promise(resolve => {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = accept;
    input.onchange = () => resolve(input.files[0]);
    input.oncancel = () => resolve(null);
    input.click();
  });
}

// Check dimensions before requesting a large bitmap. Like Decal.mm, reject
// missing end markers even if the browser can recover a partial image.
function imageSize(data) {
  const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
  const end = data.length;
  if (end >= 45 && view.getUint32(0) === 0x89504e47 && view.getUint32(4) === 0x0d0a1a0a &&
      view.getUint32(12) === 0x49484452 && view.getUint32(end - 12) === 0 &&
      view.getUint32(end - 8) === 0x49454e44 && view.getUint32(end - 4) === 0xae426082) {
    return [view.getUint32(16), view.getUint32(20)];
  }
  if (end > 4 && view.getUint16(0) === 0xffd8 && view.getUint16(end - 2) === 0xffd9) {
    // Skip JPEG metadata segments until the start-of-frame marker.
    let p = 2;
    while (p < end && data[p] === 0xff) {
      while (data[p] === 0xff) p++;
      const marker = data[p++];
      if (marker === 0xda || p + 2 > end) break;
      const length = view.getUint16(p);
      if (length < 2 || p + length > end) break;
      if (length >= 8 && marker >= 0xc0 && marker <= 0xcf && ![0xc4, 0xc8, 0xcc].includes(marker))
        return [view.getUint16(p + 5), view.getUint16(p + 3)];
      p += length;
    }
  }
  throw new Error('Choose a complete PNG or JPEG image');
}

export function checkImage(data, maxDimension = 2048) {
  const [w, h] = imageSize(data);
  if (!w || !h || w > maxDimension || h > maxDimension)
    throw new Error(`Choose a PNG or JPEG up to ${maxDimension} × ${maxDimension}`);
  if (w * h > 100000000)
    throw new Error('Choose an image up to 100 megapixels');
  return [w, h];
}

async function decodeImage(data, encoded) {
  checkImage(data, 32768);
  const bitmap = await createImageBitmap(new Blob([data]), {imageOrientation: 'from-image'});
  const canvas = document.createElement('canvas');
  const scale = Math.min(1, 1536 / Math.max(bitmap.width, bitmap.height));
  const width = canvas.width = Math.max(1, Math.round(bitmap.width * scale));
  const height = canvas.height = Math.max(1, Math.round(bitmap.height * scale));
  const context = canvas.getContext('2d', {alpha: false, colorSpace: 'srgb'});
  try {
    context.fillStyle = '#073044'; // Same sRGB conversion of the base paint as Decal.mm.
    context.fillRect(0, 0, width, height);
    context.imageSmoothingQuality = 'high';
    context.drawImage(bitmap, 0, 0, width, height);
  } finally {
    bitmap.close();
  }
  // Keep an existing project's exact encoded bytes. A new import is flattened,
  // oriented and stripped of source metadata before embedding the PNG.
  const base64 = encoded ?? canvas.toDataURL('image/png').split(',')[1];
  if (!base64 || base64.length > 12 * MiB) throw new Error('Could not embed decal in project');
  const rgba = new Uint8Array(context.getImageData(0, 0, width, height).data.buffer);
  return {width, height, rgba, base64};
}

async function embeddedImage(text) {
  let project;
  try {
    project = JSON.parse(text);
  } catch {
    throw new Error('Expected a valid Bellworks project');
  }
  if (!project || !Object.hasOwn(project, 'decal')) return null;
  const encoded = project.decal;
  if (typeof encoded !== 'string' || !encoded.length || encoded.length > 12 * MiB ||
      encoded.length % 4 || /\s/.test(encoded)) throw new Error('Invalid embedded decal');
  const binary = atob(encoded);
  const data = new Uint8Array(binary.length);
  for (let i = 0; i < data.length; ++i) data[i] = binary.charCodeAt(i);
  return decodeImage(data, encoded);
}

function openDrafts() {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open('bellworks-workshop-drafts', 1);
    request.onupgradeneeded = () => request.result.createObjectStore('drafts');
    request.onsuccess = () => {
      const db = request.result;
      db.onversionchange = () => db.close();
      resolve(db);
    };
    request.onerror = () => reject(request.error);
  });
}

function draft(db, text) {
  return new Promise((resolve, reject) => {
    const tx = db.transaction('drafts', text === undefined ? 'readonly' : 'readwrite');
    const store = tx.objectStore('drafts');
    const request = text === undefined ? store.get('workspace') : store.put(text, 'workspace');
    tx.oncomplete = () => resolve(request.result);
    tx.onabort = () => reject(tx.error ?? new Error('Could not access the local draft'));
  });
}

export function createProjects(w, notify) {
  const {send, read, bytes} = strings(w);
  let db;

  function checked(result) {
    if (!result) throw new Error(read(w.projectError()));
    return result;
  }
  function snapshot() {
    return read(checked(w.projectJSON()));
  }
  function checkRevision(revision) {
    if (revision !== w.revision()) throw new Error('The table changed during loading · try again');
  }
  async function load(text, source, revision) {
    if (typeof text !== 'string' || text.length > 13 * MiB)
      throw new Error('Choose a project file up to 13 MiB');
    const image = await embeddedImage(text);
    checkRevision(revision);
    // The only mutating call occurs after the whole image is ready. C++ then
    // validates the plan and its geometry before replacing anything.
    send(text, ptr => {
      if (!image) checked(w.projectLoad(ptr, source, 0, 0, 0));
      else bytes(image.rgba, pixels => checked(w.projectLoad(ptr, source, image.width, image.height, pixels)));
    });
  }
  async function restore() {
    const revision = w.revision();
    let connection;
    try {
      connection = await openDrafts();
      const text = await draft(connection);
      if (text !== undefined) await load(text, 1, revision);
      db = connection;
    } catch (error) {
      // Do not overwrite an unreadable draft, e.g. one with a missing custom part.
      connection?.close();
      notify('Autosave off · use Save to keep your work. ' + error.message);
    }
  }
  async function autosave() {
    if (!db) return;
    try {
      await draft(db, snapshot());
    } catch (error) {
      notify('Could not autosave · use Save to keep your work. ' + error.message);
    }
  }
  function action(fn) {
    return async () => {
      try {
        await fn();
      } catch (error) {
        notify(error.message);
      }
    };
  }
  const save = action(() => {
    const link = document.createElement('a');
    const url = URL.createObjectURL(new Blob([snapshot()], {type: 'application/json'}));
    link.href = url;
    link.download = 'Marble run.bellworks';
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 30000);
  });
  const open = action(async () => {
    const revision = w.revision();
    const file = await choose('.bellworks');
    if (!file) return;
    if (!file.size || file.size > 13 * MiB) throw new Error('Choose a project file up to 13 MiB');
    await load(new TextDecoder('utf-8', {fatal: true}).decode(await file.arrayBuffer()), 0, revision);
  });
  const jump = action(async () => {
    const revision = w.revision();
    const response = await fetch('./jump.bellworks');
    if (!response.ok) throw new Error('Could not load the six-unit jump');
    await load(await response.text(), 2, revision);
  });
  const decal = action(async () => {
    const revision = w.revision();
    const file = await choose('image/png,image/jpeg');
    if (!file) return;
    if (!file.size || file.size > 64 * MiB) throw new Error('Choose a PNG or JPEG up to 64 MiB');
    const image = await decodeImage(new Uint8Array(await file.arrayBuffer()));
    checkRevision(revision);
    send(image.base64, ptr => bytes(image.rgba,
      pixels => checked(w.projectDecal(ptr, image.width, image.height, pixels))));
  });
  return {restore, autosave, save, open, jump, decal};
}
