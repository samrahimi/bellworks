// Workshop and Classic share the same StageKit draw lists. Only transforms,
// material values and camera data need uploading every frame.
const hdr = 'rgba16float', depth = 'depth32float', srgb = 'rgba8unorm-srgb';
const modes = {
  High:     {width: 2048, map: 2048, mirror: .75, ao: 14, shadows: 10, blur: 28, flare: 10},
  Balanced: {width: 1728, map: 1536, mirror: .5,  ao: 10, shadows:  7, blur: 14, flare:  5},
  Fast:     {width: 1280, map: 1024, mirror: .4,  ao:  6, shadows:  4, blur:  6, flare:  3}
};
export const qualities = Object.keys(modes);

async function shader(device, label, code) {
  const module = device.createShaderModule({label, code});
  const info = await module.getCompilationInfo();
  const errors = info.messages.filter(m => m.type === 'error');
  if (errors.length) throw new Error(label + ' ' + errors.map(m => m.lineNum + ' ' + m.message).join('\n'));
  return module;
}
const source = async name => {
  const response = await fetch('./' + name + '.wgsl');
  if (!response.ok) throw new Error('Missing shader ' + name);
  return response.text();
};

export async function createRenderer(canvas, wasm, onError) {
  if (!window.isSecureContext) throw new Error('WebGPU needs a secure connection. Open Bellworks over HTTPS or localhost.');
  if (!navigator.gpu) throw new Error('WebGPU is unavailable in this browser. Try an updated browser and operating system with WebGPU support.');
  const adapter = await navigator.gpu.requestAdapter({powerPreference:'high-performance'});
  if (!adapter) throw new Error('The browser could not find a WebGPU adapter. Check graphics acceleration.');
  const device = await adapter.requestDevice();
  device.addEventListener('uncapturederror', e => onError(e.error));
  device.lost.then(info => onError(new Error('GPU device lost. Reload to restart. ' + info.message)));
  const context = canvas.getContext('webgpu');
  if (!context) throw new Error('This browser could not create a WebGPU canvas.');
  const format = navigator.gpu.getPreferredCanvasFormat();
  context.configure({device, format, alphaMode: 'opaque'});
  const [common, geometry, lighting, post] =
    await Promise.all(['uniforms', 'scene', 'lighting', 'film'].map(source));
  const [scene, film] = await Promise.all([
    shader(device, 'Scene', common + geometry + lighting),
    shader(device, 'Film', common + post)
  ]);
  const buffer = (size, usage) => device.createBuffer({size, usage: usage | GPUBufferUsage.COPY_DST});
  const upload = (ptr, size, usage) => {
    const buf = buffer(Math.ceil(size / 4) * 4, usage);
    device.queue.writeBuffer(buf, 0, wasm.memory.buffer, ptr, buf.size);
    return buf;
  };
  const uniforms = buffer(368, GPUBufferUsage.UNIFORM);
  let instanceBuffer = buffer(4096 * 96, GPUBufferUsage.VERTEX);
  const meshes = new Map(), materials = new Map();
  const stride = wasm.batchWords();
  const tile = device.createSampler({addressModeU:'repeat', addressModeV:'repeat',
    magFilter:'linear', minFilter:'linear', mipmapFilter:'linear'});
  const linear = device.createSampler({magFilter:'linear', minFilter:'linear', mipmapFilter:'linear'});
  const pcf = device.createSampler({magFilter:'linear', minFilter:'linear', compare:'less-equal'});
  const attributes = (count, start) => Array.from({length:count}, (_, i) =>
      ({shaderLocation:start+i, offset:i*16, format:'float32x4'}));
  const layout = [{arrayStride:32, attributes:attributes(2,0)},
                  {arrayStride:96, stepMode:'instance', attributes:attributes(6,2)}];
  function pipeline(module, vertex, fragment, targets, constants={}, mesh=false) {
    return device.createRenderPipelineAsync({
      label:fragment || vertex, layout:'auto',
      vertex:{module, entryPoint:vertex, buffers:mesh ? layout : []},
      fragment:fragment ? {module, entryPoint:fragment, targets:targets.map(format => ({format})), constants} : undefined,
      primitive:{frontFace:vertex === 'reflectedModel' ? 'cw' : 'ccw', cullMode:mesh ? 'back' : 'none'},
      depthStencil:mesh ? {format:depth, depthWriteEnabled:true, depthCompare:'less'} : undefined
    });
  }
  const [shadow, mirror, surface, pyramid, present, albedoMip] = await Promise.all([
    pipeline(scene,'shadow',null,[],{},true),
    pipeline(scene,'reflectedModel','mirror',[hdr],{},true),
    pipeline(scene,'model','surface',[hdr,hdr],{},true),
    pipeline(film,'screen','pyramid',[hdr]),
    pipeline(film,'screen','present',[format]),
    pipeline(film,'screen','albedoMip',[srgb])
  ]);
  function group(pipe, index, ...resources) {
    return device.createBindGroup({layout:pipe.getBindGroupLayout(index),
      entries:resources.map((resource,binding) => ({binding, resource}))});
  }
  const camera = pipe => group(pipe,0,{buffer:uniforms});
  const shadowCamera = camera(shadow);
  const variants = new Map();
  let current, light, develop, targets;
  async function quality(name) {
    const mode = modes[name];
    if (!variants.has(mode)) {
      variants.set(mode, Promise.all([
        pipeline(scene,'fullscreen','illuminate',[hdr],{AO_SAMPLES:mode.ao, SHADOW_SAMPLES:mode.shadows}),
        pipeline(film,'screen','develop',['rgba8unorm'],{BLUR_SAMPLES:mode.blur, STREAK_SAMPLES:mode.flare})
      ]));
    }
    [light,develop] = await variants.get(mode);
    current = mode;
  }

  function resize() {
    const aspect = Math.max(1,canvas.clientWidth) / Math.max(1,canvas.clientHeight);
    // Match the native render budget even on Retina displays. HTML stays sharp.
    const width = Math.max(64,Math.round(current.width * Math.min(1, Math.sqrt(aspect*9/16))));
    const height = Math.max(64,Math.min(device.limits.maxTextureDimension2D, Math.round(width / aspect)));
    if (targets && canvas.width === width && canvas.height === height && targets.mode === current) return;
    targets?.textures.forEach(tex => tex.destroy());
    canvas.width = width;
    canvas.height = height;
    targets = makeTargets(width,height,current.map);
  }

  function makeTargets(width,height,mapSize) {
    const textures = [];
    function image(label, format, w=width, h=height, mipLevelCount=1) {
      const tex = device.createTexture({label, size:[w,h], format, mipLevelCount,
        usage:GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING});
      textures.push(tex);
      return tex;
    }
    const reflection = image('Table reflection',hdr,Math.floor(width*current.mirror),Math.floor(height*current.mirror),5);
    const mirrorDepth = image('Reflection depth',depth,reflection.width,reflection.height).createView();
    const shadowMap = image('Shadow',depth,mapSize,mapSize).createView();
    const paint = image('Paint',hdr).createView();
    const normals = image('Surface',hdr).createView();
    const z = image('Depth',depth).createView();
    const lit = image('HDR',hdr).createView();
    const filmColor = image('Tone mapped','rgba8unorm').createView();
    const levels = (tex, n) => Array.from({length:n}, (_,baseMipLevel) =>
        tex.createView({baseMipLevel,mipLevelCount:1}));
    const refl = levels(reflection,5);
    const glow = levels(image('Bloom',hdr,width>>1,height>>1,5),5);
    const down = chain => chain.slice(1).map((out,i) => [out,group(pyramid,0,chain[i],linear)]);
    return {textures, mode:current, paint, normals, z, shadowMap, mirrorDepth, refl, lit, filmColor,
      reflectMips:down(refl), bloomMips:down([lit,...glow]),
      lightCamera:camera(light), lighting:group(light,1,paint,normals,z,shadowMap,reflection.createView(),linear,pcf),
      develop:group(develop,0,lit,linear,...glow,{buffer:uniforms}),
      present:group(present,0,filmColor,linear)};
  }

  const attachment = view => ({view,loadOp:'clear',storeOp:'store',clearValue:[0,0,0,0]});
  function makeMaterial(ptr, width, height, full) {
    // The white texel is shared by all untextured primitives and meshes.
    const pixels = ptr ? new Uint8Array(wasm.memory.buffer,ptr,width*height*4)
                       : new Uint8Array([255,255,255,255]);
    if (!ptr) width = height = 1;
    const mipLevelCount = 1 + Math.floor(Math.log2(Math.max(width,height)));
    const texture = device.createTexture({label:'Albedo', size:[width,height], format:srgb, mipLevelCount,
      usage:GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST | GPUTextureUsage.RENDER_ATTACHMENT});
    device.queue.writeTexture({texture},pixels,{bytesPerRow:width*4},[width,height]);
    const mip = baseMipLevel => texture.createView({baseMipLevel,mipLevelCount:1});
    for (let i=1; i<mipLevelCount; ++i) {
      full(albedoMip,mip(i),group(albedoMip,0,mip(i-1),linear));
    }
    const view = texture.createView();
    return {texture, surface:group(surface,0,{buffer:uniforms},view,tile),
                     mirror:group(mirror,0,{buffer:uniforms},view,tile)};
  }

  // wasm.frame() and wasm.thumbnail() replace the draw list and may grow
  // memory. Only GPU resources persist across frames, keyed by immutable IDs.
  function readDraws(full, preview) {
    const batches = new Uint32Array(wasm.memory.buffer, wasm.batchesPtr(), wasm.batchesCount()*stride);
    const draws = [];
    for (let i=0; i<batches.length; i+=stride) {
      if (!batches[i+5]) continue;
      const [vertices,n,indices,indexCount,first,count,id,indexBytes,tex,pixels,w,h] = batches.subarray(i,i+stride);
      let mesh = meshes.get(id);
      if (!mesh) {
        mesh = {vertices:upload(vertices,n*32,GPUBufferUsage.VERTEX),
                indices:upload(indices,indexCount*indexBytes,GPUBufferUsage.INDEX),
                type:indexBytes===2 ? 'uint16' : 'uint32', indexCount};
        meshes.set(id,mesh);
      }
      let material = materials.get(tex);
      if (!material) {
        material = makeMaterial(pixels,w,h,full);
        materials.set(tex,material);
      }
      mesh.used = material.used = true;
      draws.push({mesh,material,count,first});
    }
    // Keep the main scene while generating previews, and release each
    // preview's own resources once a new image is submitted.
    for (const [id,m] of meshes) {
      if (!preview) m.inScene = m.used;
      if (!m.inScene && !m.used && m.type === 'uint32') {
        m.vertices.destroy();
        m.indices.destroy();
        meshes.delete(id);
      }
      m.used = false;
    }
    for (const [id,m] of materials) {
      if (!preview) m.inScene = m.used;
      if (!m.inScene && !m.used) {
        m.texture.destroy();
        materials.delete(id);
      }
      m.used = false;
    }
    return draws;
  }

  function renderTo(t, destination) {
    device.queue.writeBuffer(uniforms,0,wasm.memory.buffer,wasm.uniformsPtr(),uniforms.size);
    const size = wasm.instancesCount()*96;
    if (size > instanceBuffer.size) {
      instanceBuffer.destroy();
      instanceBuffer = buffer(2 ** Math.ceil(Math.log2(size)),GPUBufferUsage.VERTEX);
    }
    device.queue.writeBuffer(instanceBuffer,0,wasm.memory.buffer,wasm.instancesPtr(),size);
    const commands = device.createCommandEncoder();
    const draws = readDraws(full,destination !== context);
    function draw(pipe, outputs, depthView) {
      const pass = commands.beginRenderPass({label:pipe.label, colorAttachments:outputs.map(attachment),
        depthStencilAttachment:{view:depthView,depthLoadOp:'clear',depthClearValue:1,
                                depthStoreOp:pipe === mirror ? 'discard' : 'store'}});
      pass.setPipeline(pipe);
      if (pipe === shadow) pass.setBindGroup(0,shadowCamera);
      pass.setVertexBuffer(1,instanceBuffer);
      let bound;
      for (const {mesh,material,count,first} of draws) {
        if (pipe !== shadow && bound !== material) {
          pass.setBindGroup(0,pipe === surface ? material.surface : material.mirror);
          bound = material;
        }
        pass.setVertexBuffer(0,mesh.vertices);
        pass.setIndexBuffer(mesh.indices,mesh.type);
        pass.drawIndexed(mesh.indexCount,count,0,0,first);
      }
      pass.end();
    }
    function full(pipe, output, inputs, extra) {
      const pass = commands.beginRenderPass({label:pipe.label,colorAttachments:[attachment(output)]});
      pass.setPipeline(pipe);
      pass.setBindGroup(0,inputs);
      if (extra) pass.setBindGroup(1,extra);
      pass.draw(3);
      pass.end();
    }
    draw(mirror,[t.refl[0]],t.mirrorDepth);
    draw(shadow,[],t.shadowMap);
    draw(surface,[t.paint,t.normals],t.z);
    for (const [out,input] of t.reflectMips) full(pyramid,out,input);
    full(light,t.lit,t.lightCamera,t.lighting);
    for (const [out,input] of t.bloomMips) full(pyramid,out,input);
    full(develop,t.filmColor,t.develop);
    full(present,destination.getCurrentTexture().createView(),t.present);
    device.queue.submit([commands.finish()]);
  }
  function render() {
    resize();
    renderTo(targets,context);
  }
  let gallery, preview;
  function thumbnail(index) {
    if (!gallery) {
      // Some browsers expose WebGPU on a regular canvas only.
      if (typeof OffscreenCanvas !== 'undefined') {
        gallery = new OffscreenCanvas(288,162).getContext('webgpu');
      }
      if (!gallery) {
        const scratch = document.createElement('canvas');
        scratch.width = 288;
        scratch.height = 162;
        gallery = scratch.getContext('webgpu');
      }
      if (!gallery) throw new Error('Could not create a WebGPU canvas for part previews.');
      gallery.configure({device,format,alphaMode:'opaque'});
    }
    if (preview?.mode !== current) {
      preview?.textures.forEach(tex => tex.destroy());
      preview = makeTargets(288,162,512);
    }
    wasm.thumbnail(index);
    renderTo(preview,gallery);
    return gallery.canvas.transferToImageBitmap?.() ?? gallery.canvas;
  }
  async function warmup() {
    // Finish any deferred driver compilation before starting the simulation.
    render();
    await device.queue.onSubmittedWorkDone();
  }
  return {quality, render, warmup, thumbnail};
}
