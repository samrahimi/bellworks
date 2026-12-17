// Run the real WebGPU build in a disposable Chrome profile on its own origin.
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import {readFileSync} from 'node:fs';
import {createRequire} from 'node:module';
const {chromium} = createRequire(import.meta.url)('./.tools/node_modules/playwright-core');
const server = spawn('./serve',['0'], {env:{...process.env,PYTHONUNBUFFERED:'1'},stdio:['ignore','pipe','ignore']});
let browser, page;
const errors = [];
try {
  const [address] = await once(server.stdout,'data');
  const url = String(address).match(/http:\/\/127\.0\.0\.1:\d+\//)[0];
  browser = await chromium.launch({channel:'chrome',headless:!process.env.HEADED,args:['--mute-audio']});
  const $ = s=>page.locator(s);
  const tool = (n,v)=>$('[data-tool="'+n+'"]'+(v==null?'':'[data-value="'+v+'"]'));
  const click = (n,v)=>tool(n,v).click();
  const select = id=>$('[data-id="'+id+'"]').click();
  const board = ()=>$('.shelf .count').textContent();
  const press = k=>page.keyboard.press(k);
  async function openWorkshop(options) {
    page = await browser.newPage({acceptDownloads:true,...options});
    page.on('requestfailed',r=>errors.push(r.url()+' '+r.failure().errorText));
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',m=>{ if (m.type()==='error') errors.push(m.text()); });
    page.setDefaultTimeout(8000);
    await page.addInitScript(()=>sessionStorage.setItem('bellworks-install-dismissed','1'));
    await page.goto(url, {waitUntil:'domcontentloaded'});
    await tool('Test').waitFor({state:'visible',timeout:15000});
    await $('#startup').waitFor({state:'hidden',timeout:15000});
    assert.equal(await board(),'19 placed');
  }
  async function preview(name) {
    if (process.argv.includes('--screenshots')) await page.screenshot({path:'.tools/'+name+'.png'});
  }
  async function file(open,source) {
    const input = page.waitForEvent('filechooser');
    await open();
    await (await input).setFiles(source);
  }
  async function save() {
    const download = page.waitForEvent('download');
    await click('Save');
    return JSON.parse(readFileSync(await (await download).path()));
  }
  const project = obj=>file(()=>click('Open'), {name:'Roundtrip.bellworks',
      mimeType:'application/json',buffer:Buffer.from(JSON.stringify(obj))});

  await openWorkshop({viewport:{width:1440,height:810}});
  await click('New');
  await select('start');
  await select('straight');
  assert.equal(await board(),'2 placed');
  await click('SetValue',1);
  await $('#number input').fill('3');
  await press('Enter');
  await select('straight');
  await click('Top');
  await page.waitForTimeout(900);
  const test = await save();
  assert.equal(test.pieces[1].settings.length,3);
  assert.equal(test.pieces.length,3);
  await click('Undo');
  assert.equal(await board(),'2 placed');
  await click('Redo');
  assert.equal(await board(),'3 placed');

  // The controls hug the viewport edges, but the camera stays centered.
  const original = page.viewportSize();
  async function resize({width,height}) {
    await page.setViewportSize({width,height});
    await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
  }
  const panels = ['toolbar','parts','properties'];
  const togglePanel = name=>$('[data-panel="'+name+'"]');
  async function checkLayout() {
    const {width,height}=page.viewportSize();
    const inside = r=>r && r.x>=0 && r.y>=0 && r.x+r.width<=width+.5 && r.y+r.height<=height+.5;
    for (const name of panels) {
      const panel = await $('#studio-'+name).boundingBox();
      assert(inside(panel),name+' outside '+width+'×'+height);
      if (name==='toolbar') assert(panel.y<=24, 'Top gutter at '+width);
      if (name==='parts') assert(panel.x<=24, 'Parts gutter at '+width);
      assert(inside(await togglePanel(name).boundingBox()),name+' toggle outside '+width+'×'+height);
    }
    const bad = await $('#studio button:visible').evaluateAll(buttons=>buttons.filter(b=>{
      const r=b.getBoundingClientRect(), bounds=document.querySelector('#studio').getBoundingClientRect();
      return r.width<44 || r.height<44 || r.left<bounds.left-.5 || r.right>bounds.right+.5 ||
        r.top<bounds.top-.5 || r.bottom>bounds.bottom+.5 ||
        !b.contains(document.elementFromPoint(r.x+r.width/2,r.y+r.height/2));
    }).map(b=>b.outerHTML.slice(0,100)));
    assert.deepEqual(bad,[],'Undersized, clipped or obstructed controls at '+width+'×'+height);
    await preview('studio-'+width);
  }
  for (const [width,height] of [[1512,982],[852,393]]) {
    await resize({width,height});
    await checkLayout();
    await select('straight');
    assert.equal(await board(),'4 placed');
    // Pick the same three-unit rail as the Shift-click below, not the new rail.
    const ratio = Math.min(width/original.width,height/original.height);
    await page.mouse.click(width/2+(645-original.width/2)*ratio,height/2+(211-original.height/2)*ratio);
    await click('SetValue',1);
    await $('#number').waitFor();
    assert.equal(await $('#number input').inputValue(),'3');
    await press('Escape');
    await click('Undo');
    assert.equal(await board(),'3 placed');
  }
  await resize(original);
  console.log('Workshop edge spacing, tile placement and picking passed at both aspect ratios.');

  // In top view, pick the two rails, group, drag four grid units and raise them.
  await page.mouse.click(740,211);
  await page.keyboard.down('Shift');
  await page.mouse.click(645,211);
  await page.keyboard.up('Shift');
  await press('g');
  await page.getByText('Group · 2',{exact:true}).waitFor();
  await page.mouse.move(740,211);
  await page.mouse.down();
  await page.mouse.move(740,359,{steps:12});
  await page.mouse.up();
  await press(']');
  const moved = await save();
  assert.ok(moved.pieces[1].group);
  assert.equal(moved.pieces[1].group,moved.pieces[2].group);
  for (const i of [1,2]) {
    assert.equal(moved.pieces[i].z,test.pieces[i].z+4);
    assert.equal(moved.pieces[i].y,test.pieces[i].y+.5);
  }
  await press('g');
  assert.ok(!(await save()).pieces[1].group);
  for (let i=0; i<4; i++) await press('z');
  assert.deepEqual((await save()).pieces,test.pieces);
  console.log('Placement, settings, group drag, height and undo passed.');

  await click('Tab',1);
  await click('Tab',2);
  await click('Tab',3);
  await $('[data-id="custom.tide-bridge"]').waitFor();
  await file(()=>click('Import'),'public/TideBridge/bridge.obj');
  await $('dialog.custom-part input').fill('My bridge');
  await $('dialog.custom-part button[type=submit]').click();
  await page.getByText('My bridge',{exact:true}).waitFor();
  await click('Guide');
  await file(()=>page.getByText('Open .bell file').click(),{name:'part.bell',mimeType:'text/plain',
      buffer:Buffer.from('part custom.sunset Sunset\ncolor #dd3311\nline 2\n')});
  await page.getByText('Sunset',{exact:true}).waitFor();
  await select('custom.sunset');
  assert.equal(await board(),'4 placed');
  await file(()=>click('Decal'),'public/TideBridge/enamel.png');
  await tool('RemoveDecal').waitFor();
  const decal = await save();
  assert.ok(decal.decal);
  await page.reload();
  await tool('RemoveDecal').waitFor();
  assert.equal(await board(),'4 placed');
  await click('Tab',3);
  await page.getByText('Sunset',{exact:true}).waitFor();
  await click('New');
  await project(decal);
  await tool('RemoveDecal').waitFor();
  assert.deepEqual(await save(),decal);
  console.log('OBJ wizard, scripts, decal, reload and project round trip passed.');

  await click('View');
  await click('Example');
  await click('JumpDemo');
  await $('.finding').waitFor();
  assert.match(await $('.finding').textContent(),/Jump caught/);
  await click('Setup');
  await click('Interval',1);
  await click('Count',1);
  await click('Count',-1);
  await click('Test');
  await $('#telemetry').waitFor();
  const toggle = $('#toggle-controls'), play = $('#play');
  const normalWidth = (await play.boundingBox()).width;
  await toggle.click();
  await $('#telemetry').waitFor({state:'hidden'});
  assert.deepEqual(await $('button:visible').evaluateAll(buttons => buttons.map(b=>b.id).sort()),
    ['play','toggle-controls']);
  assert((await play.boundingBox()).width < normalWidth/2);
  assert(await $('#play > svg').isVisible());
  assert(await $('#play span').isHidden());
  await preview('quiet-run');
  await play.click();
  await $('#play[data-playing=false]').waitFor();
  await play.click();
  await $('#play[data-playing=true]').waitFor();
  await toggle.click();
  await $('#telemetry').waitFor();
  await page.getByText('Pause',{exact:true}).waitFor();
  await press('f');
  await page.getByText('Following',{exact:true}).waitFor();
  await page.getByText('Ball 3 / 3',{exact:true}).waitFor({timeout:25000});
  console.log('Reached the third release in follow mode at',await $('#fps').textContent());
  await $('#plot').click({position:{x:85,y:12}});
  await page.getByText('Resume',{exact:true}).waitFor();
  await $('#replay').click();
  await page.getByText('Pause',{exact:true}).waitFor();
  await press('h');
  await $('#telemetry').waitFor({state:'hidden'});
  assert(await toggle.isVisible() && await play.isVisible());
  await press('b');
  await tool('New').waitFor();
  assert(await toggle.isHidden());
  await click('Classic');
  await $('#phase').waitFor();
  await press('h');
  await $('#phase').waitFor({state:'hidden'});
  await press('h');
  await $('#phase').waitFor();
  await $('#back').click();
  console.log('Compact playback controls, pause/resume, H and B passed.');
  await click('Example');
  await click('Starter');
  assert.equal(await board(),'19 placed');
  await press('Space');
  await $('#telemetry').waitFor();
  console.log('Jump prediction, timed marbles, graph, replay and Classic passed.');

  // Exercise touch input in a fresh profile, with a selected rail in both orientations.
  await page.close();
  await openWorkshop({viewport:{width:390,height:844},isMobile:true,hasTouch:true});
  if (await tool('New').isHidden()) await $('[data-menu=project]').tap();
  await tool('New').tap();
  await $('.shelf [data-id=start]').tap();
  await $('.shelf [data-id=straight]').tap();
  assert.equal(await board(),'2 placed');

  await $('[data-slice="1"]').tap();
  assert(await $('[data-id=straight]').isHidden());
  await $('[data-slice="-1"]').tap();
  await $('[data-menu=base-settings]').tap();
  await tool('Width',2).tap();
  await tool('Width',-2).tap();
  await $('.base-settings [data-close]').tap();
  await tool('Setup').tap();
  await $('.setup [data-close]').tap();
  assert(await $('.setup').isHidden());
  await $('[data-menu=piece-actions]').tap();
  await $('.piece-actions [data-close]').tap();
  async function checkPanels() {
    const contents = {toolbar:tool('Test'),parts:$('.shelf [data-id=straight]'),properties:tool('SetValue',0)};
    const hidden = new Set();
    for (const name of ['toolbar','parts','properties','parts','properties','toolbar']) {
      await togglePanel(name).tap();
      if (hidden.has(name)) hidden.delete(name);
      else hidden.add(name);
      for (const p of panels) {
        assert(await togglePanel(p).isVisible(),p+' toggle hidden after toggling '+name);
        assert.equal(await togglePanel(p).getAttribute('aria-expanded'),String(!hidden.has(p)));
        assert.equal(await contents[p].isHidden(),hidden.has(p),p+' visibility after toggling '+name);
      }
    }
  }
  async function checkSteppers() {
    const fields = $('#studio-properties .stepper:has([data-tool=SetValue])');
    const values = async ()=>(await fields.allTextContents()).map(s=>Number(s.match(/-?\d+(?:\.\d+)?/)[0]));
    const initial = await values();
    assert.equal(initial.length,3);
    for (const [i,label] of ['Height','Length','Rise'].entries()) {
      const group = fields.nth(i);
      const action = i ? 'Parameter' : 'Height';
      assert.equal(await group.locator('[data-tool=SetValue]').getAttribute('data-value'),String(i));
      const plus = group.locator(tool(action,i||1));
      const minus = group.locator(tool(action,-(i||1)));
      const next = initial.slice();
      next[i]+=.5;
      await plus.tap();
      assert.deepEqual(await values(),next,'Increase '+label);
      await minus.tap();
      assert.deepEqual(await values(),initial,'Decrease '+label);
    }
  }
  for (const viewport of [{width:390,height:844},{width:852,height:393}]) {
    await resize(viewport);
    await checkLayout();
    await checkPanels();
    await checkSteppers();
  }
  for (const [width,height] of [[320,568],[568,320],[375,667],[667,375],[768,1024],[1280,720]]) {
    await resize({width,height});
    await checkLayout();
  }
  await resize({width:390,height:844});
  await tool('Check').tap();
  await $('.finding').waitFor();
  for (const name of ['parts','toolbar','parts','toolbar']) await togglePanel(name).tap();
  await tool('Finding',0).tap();
  assert.deepEqual(errors,[]);
  console.log('Touch placement, independent panels and paired steppers passed in portrait and landscape.');
} catch (err) {
  console.error(errors);
  if (page && !page.isClosed()) {
    console.error(await page.locator('body').innerText());
    await page.screenshot({path:'.tools/fail.png'});
  }
  throw err;
} finally {
  server.kill();
  await browser?.close();
}
