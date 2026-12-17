// Use BELLWORKS_URL to check a hosted Studio in a disposable Chrome profile.
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import {readFileSync} from 'node:fs';
import {createRequire} from 'node:module';
const {chromium} = createRequire(import.meta.url)('./.tools/node_modules/playwright-core');
const errors = [];
let server, browser, page;
try {
  let url = process.env.BELLWORKS_URL;
  if (!url) {
    server = spawn('./serve',['0'],{stdio:['ignore','pipe','ignore']});
    const [address] = await once(server.stdout,'data');
    url = String(address).trim();
  }
  browser = await chromium.launch({channel:'chrome',headless:!process.env.HEADED,args:['--mute-audio']});
  const context = await browser.newContext({viewport:{width:1440,height:900},acceptDownloads:true});
  context.setDefaultTimeout(20000);
  await context.addInitScript(()=>{
    if (/^https?:$/.test(location.protocol)) sessionStorage.setItem('bellworks-install-dismissed','1');
  });
  context.on('page',p=>p.on('pageerror',e=>errors.push(e.message)));
  context.on('console',m=>{ if (m.type()==='error') errors.push(m.text()); });
  context.on('requestfailed',r=>errors.push(r.url()+' '+r.failure().errorText));
  const $ = s=>page.locator(s);
  const tool = (n,v)=>$('[data-tool="'+n+'"]'+(v==null?'':'[data-value="'+v+'"]'));
  async function studioReady() {
    await tool('Test').waitFor();
    await $('#startup').waitFor({state:'hidden'});
  }
  async function openTab(selector) {
    const tab = context.waitForEvent('page');
    await $(selector).click();
    page = await tab;
    await page.waitForLoadState('domcontentloaded');
  }
  async function save() {
    const download = page.waitForEvent('download');
    await tool('Save').click();
    return JSON.parse(readFileSync(await (await download).path()));
  }
  async function setValue(index,value) {
    await tool('SetValue',index).click();
    await $('#number input').fill(String(value));
    await $('#number button.primary').click();
    await $('#number').waitFor({state:'hidden'});
  }

  // This draft also tests that editing a shared demo leaves existing work intact.
  const studio = page = await context.newPage();
  await studio.goto(url);
  await studioReady();
  await tool('New').click();
  await $('.shelf [data-id=start]').click();
  await tool('Tab',3).click();
  await $('.shelf [data-id=branch]').click();
  const odds = ()=>$('.fields [data-tool=SetValue]:not([data-value="0"]) b').allTextContents();
  await setValue(1,.72);
  assert.deepEqual(await odds(),['0.72','0.28']);
  await setValue(2,.63);
  assert.deepEqual(await odds(),['0.37','0.63']);
  await $('.shelf [data-id=synapse]').click();
  assert.equal(await $('.shelf .count').textContent(),'3 placed');
  await setValue(1,61);
  await tool('Parameter',1).click();
  assert.equal(await $('.threshold b').textContent(),'62 N');
  const draft = await save();
  assert.deepEqual([draft.width,draft.depth],[24,16]);
  assert.deepEqual(draft.pieces.map(p=>p.id),['start','branch','synapse']);
  assert.equal(draft.pieces[1].settings.leftChance,.37);
  assert.equal(draft.pieces[2].settings.threshold,62);
  await studio.reload();
  await studioReady();
  assert.deepEqual(await save(),draft);
  console.log('Custom placement, complementary probabilities, threshold, Save and reload passed.');

  await tool('Example').click();
  await openTab('.examples a.circuits');
  await $('nav [data-id=xor]').waitFor();
  await $('#loading').waitFor({state:'hidden'});
  await $('#restart').click();
  await $('#run').click();
  assert.equal(await $('#phase').textContent(),'Paused');
  await $('#run').click();
  assert.equal(await $('#run span').textContent(),'Pause');
  for (const rate of ['0.5×','0.25×','2×']) {
    await $('#rate').click();
    assert.equal(await $('#rate').textContent(),rate);
  }
  await $('#fit').click();
  for (const pressed of ['true','false']) {
    await $('#sound').click();
    assert.equal(await $('#sound').getAttribute('aria-pressed'),pressed);
  }
  await $('nav [data-id=branch]').click();
  await $('#weight').press('End');
  assert.equal(await $('#left').textContent(),'Left 1.00');
  assert.equal(await $('#right').textContent(),'Right 0.00');
  await $('#counts span').first().filter({hasText:/Left\s+8/}).waitFor();
  assert.match(await $('#counts span').last().textContent(),/Right\s+0/);
  console.log('Playback controls and routing all eight marbles left passed.');

  await $('nav [data-id=accumulator]').click();
  assert.deepEqual(await $('#patterns b').allTextContents(),['0','0','0','1']);
  await $('#sum').filter({hasText:'1 hit · 36.7 N stored · 0 pulses'}).waitFor();
  await $('#sum').filter({hasText:'2 hits · 73.4 N before reset · 1 pulse'}).waitFor();
  assert.equal(await $('#hits span').textContent(),'0.0 / 50 N');
  await $('#output.high').waitFor();
  await $('#threshold').press('End');
  assert.deepEqual(await $('#patterns b').allTextContents(),['0','0','0','0']);
  await $('#sum').filter({hasText:'2 hits · 73.4 N stored · 0 pulses'}).waitFor();
  assert.equal(await $('#output').textContent(),'Bell 0');
  const circuits=page;
  await openTab('#edit');
  await studioReady();
  const integrator=await save();
  assert.equal(integrator.marbles,2);
  assert.equal(integrator.pieces.filter(p=>p.id==='start').length,2);
  assert.equal(integrator.pieces.find(p=>p.id==='accumulator').settings.threshold,120);
  await tool('New').click();
  for(let i=0;i<2;i++) await $('.shelf [data-id=start]').click();
  await tool('Tab',3).click();
  await $('.shelf [data-id=accumulator]').click();
  assert.equal(await $('.threshold b').textContent(),'50 N');
  await setValue(1,60);
  await tool('Tab',2).click();
  await $('.shelf [data-id=bell]').click();
  await tool('Check').click();
  assert.match(await $('.finding').textContent(),/2 hits · fired 1× · 0.0 \/ 60 N stored/);
  await page.close();
  page=circuits;
  await page.bringToFront();
  console.log('Accumulator live storage, firing, reset, threshold, Studio placement and track check passed.');

  await $('nav [data-id=xor]').click();
  await $('#bits button').first().click();
  assert.equal(await $('#patterns .selected').getAttribute('data-bits'),'00');
  assert.deepEqual(await $('#patterns b').allTextContents(),['0','1','1','0']);
  // Wait for a fresh live run on every click. The truth table alone is precomputed.
  for (const bits of ['00','10','11','01']) {
    await $('#patterns [data-bits="'+bits+'"]').click();
    assert.equal((await $('#bits b').allTextContents()).join(''),bits);
    await $('#output').filter({hasText:'Bell —'}).waitFor();
    await $('#run span').filter({hasText:'Run again'}).waitFor();
    const rings = bits[0]!==bits[1];
    assert.equal(await $('#output').textContent(),rings?'Bell 1':'Bell 0',bits);
    assert.equal(await $('#phase').textContent(),rings?'Run complete':'Synapse absorbed',bits);
    assert.deepEqual(await $('#hits small').allTextContents(),bits==='00'?['Absorbed','No hit']:
      ['Fired',rings?'Fired':'Absorbed'],bits);
  }
  console.log('All four XOR rows matched the live Synapse activity and bell.');

  // The final 01 differs from the default 10. Follow the actual link and verify the rails.
  await openTab('#edit');
  await studioReady();
  const query = new URL(page.url()).searchParams;
  assert.equal(query.get('circuit'),'xor');
  assert.equal(query.get('in'),'01');
  const example = await save();
  assert.deepEqual(example.pieces.map(p=>p.id),['start','straight','slope','synapse','return-right',
    'boost','rise','straight','synapse','bell']);
  await tool('Width',2).click();
  assert.equal((await save()).width,example.width+2);
  await page.reload();
  await studioReady();
  assert.deepEqual(await save(),example);
  await page.close();
  page = studio;
  await studio.bringToFront();
  await studio.reload();
  await studioReady();
  assert.deepEqual(await save(),draft,'Editing the example replaced the regular draft');
  assert.deepEqual(errors,[]);
  console.log('Edit in Studio preserved XOR inputs, reset the example on reload and protected the draft.');
} catch (err) {
  console.error(errors);
  if (page && !page.isClosed()) console.error(page.url(),await page.locator('body').innerText());
  throw err;
} finally {
  await browser?.close();
  server?.kill();
}
