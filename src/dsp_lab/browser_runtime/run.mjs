// SPDX-License-Identifier: MIT
/** Private browser_check() subprocess entry point. */
import fs from 'node:fs/promises';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { BrowserPage } from './client.mjs';

const config = JSON.parse(await fs.readFile(process.argv[2], 'utf8'));
let page;
try {
  page = await BrowserPage.connect(config.endpoint, config.output);
  await page.call('Emulation.setDeviceMetricsOverride', {width:config.viewport[0],height:config.viewport[1],deviceScaleFactor:1,mobile:false});
  const browserVersion = await page.call('Browser.getVersion');
  await page.navigate(config.target);
  if (config.checks) {
    const suite = await import(pathToFileURL(config.checks));
    if (typeof suite.default !== 'function') throw new Error('Check module must export default async function(page)');
    await suite.default(page);
  } else {
    await page.check('Document loaded', async () => page.assert(await page.evaluate('!!document.body && document.body.children.length > 0')));
    await page.check('Image and font assets load', async () => page.assertAssetsLoaded());
  }
  if (config.fail_on_console_error) page.assertNoErrors();
  await page.screenshot('screenshot.png');
  await fs.writeFile(path.join(config.output, 'checks.json'), JSON.stringify({
    status: 'passed', checks: page.checks, browser_errors: page.errors, node_version: process.version,
    browser_version: browserVersion.product,
  }, null, 2)+'\n');
} catch (error) {
  if (page) { try { await page.screenshot('failure.png'); } catch {} }
  await fs.writeFile(path.join(config.output, 'checks.json'), JSON.stringify({
    status: 'failed', error: error.message, checks: page?.checks || [],
    browser_errors: page?.errors || [], node_version: process.version,
  }, null, 2)+'\n');
  process.exitCode = 1;
} finally {
  page?.close();
}
