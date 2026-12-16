// Check installability in a temporary Chrome profile. Never install on the host.
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import {createRequire} from 'node:module';
const {chromium} = createRequire(import.meta.url)('./.tools/node_modules/playwright-core');
const server = spawn('./serve',['0'],{stdio:['ignore','pipe','ignore']});
let profile;
try {
  const [address] = await once(server.stdout,'data');
  const url = String(address).trim();
  // Chrome reports an installability error in incognito contexts.
  profile = await chromium.launchPersistentContext('',{channel:'chrome',headless:true,hasTouch:true});
  const page = profile.pages()[0];
  page.setDefaultTimeout(15000);
  const dialog = page.locator('#install-dialog');
  const accept = page.locator('#install-accept');
  const ready = () => page.locator('#startup').waitFor({state:'hidden'});
  await page.goto(url);
  await dialog.waitFor();
  const chrome = await profile.newCDPSession(page);
  const manifest = await chrome.send('Page.getAppManifest');
  assert.equal(manifest.url,url+'manifest.webmanifest');
  assert.deepEqual(manifest.errors,[]);
  assert.deepEqual((await chrome.send('Page.getInstallabilityErrors')).installabilityErrors,[]);

  // Verify the CTA calls the captured prompt during the same user gesture.
  await page.evaluate(() => {
    Object.defineProperty(navigator,'install',{value:undefined});
    const event = new Event('beforeinstallprompt',{cancelable:true});
    event.prompt = async () => {
      window.promptActivated = navigator.userActivation.isActive;
      return {outcome:'dismissed'};
    };
    dispatchEvent(event);
    window.addEventListener('beforeinstallprompt',e=>e.stopImmediatePropagation(),true);
  });
  await accept.tap();
  await dialog.waitFor({state:'hidden'});
  assert(await page.evaluate(()=>window.promptActivated));
  await page.reload();
  await ready();
  assert(await dialog.isHidden());
  await page.locator('[data-tool=Help]').click();
  await page.locator('#help [data-install]').click();
  await dialog.waitFor();
  await page.locator('#install-dismiss').click();
  await page.setViewportSize({width:390,height:844});
  const menu = page.locator('[data-menu="project"]');
  const reopen = page.locator('#studio [data-install]');
  await menu.tap();
  await reopen.tap();
  await dialog.waitFor();
  await page.keyboard.press('Escape');
  await dialog.waitFor({state:'hidden'});

  await page.addInitScript(() => {
    window.addEventListener('beforeinstallprompt',e=>e.stopImmediatePropagation(),true);
    Object.defineProperty(navigator,'userAgent',{value:'iPhone'});
    Object.defineProperty(navigator,'install',{value:undefined});
    Object.defineProperty(navigator,'standalone',{value:location.search==='?standalone'});
    sessionStorage.removeItem('bellworks-install-dismissed');
  });
  await page.reload();
  await dialog.waitFor();
  for (const viewport of [{width:844,height:390},{width:390,height:844}]) {
    await page.setViewportSize(viewport);
    const box = await dialog.boundingBox();
    for (const button of [accept,page.locator('#install-dismiss')]) {
      const target = await button.boundingBox();
      assert(target.height>=44 && target.x>=box.x && target.x+target.width<=box.x+box.width);
      assert(target.y>=box.y && target.y+target.height<=box.y+box.height);
    }
  }
  await accept.tap();
  assert.match(await page.locator('#install-steps').innerText(),/Share.*Add to Home Screen/s);
  await page.setViewportSize({width:844,height:390});
  assert(await dialog.evaluate(el=>el.scrollHeight<=el.clientHeight));
  await page.locator('#install-dismiss').tap();
  for (const variant of ['?preview#classic','?standalone']) {
    await page.goto(url+variant);
    await ready();
    assert(await dialog.isHidden());
  }
  assert.equal(await page.locator('html').getAttribute('data-installed'),'true');
  await menu.tap();
  assert(await reopen.isHidden());
  console.log('Chrome installability, user gesture, dismissal, iPhone guidance and standalone launch passed.');
} finally {
  server.kill();
  await profile?.close();
}
