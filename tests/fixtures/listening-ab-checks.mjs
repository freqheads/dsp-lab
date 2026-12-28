// Synthetic-page integration through DSP Lab's maintained browser driver.
export default async function (page) {
  await page.check('Two neutral cases and two native players', async () => {
    const value = await page.evaluate(`(() => {
      const data=JSON.parse(document.querySelector('#session-data').textContent);
      return {cases:data.cases.length, labels:[...document.querySelector('#case').options].map(o=>o.textContent),
              players:[...document.querySelectorAll('audio')].map(a=>({controls:a.controls,preload:a.preload})),
              dataKeys:Object.keys(data)};
    })()`);
    page.assert(value.cases === 2, 'Expected exactly two synthetic cases');
    page.assert(JSON.stringify(value.labels) === JSON.stringify(['Case 1', 'Case 2']));
    page.assert(value.players.length === 2 && value.players.every(p => p.controls && p.preload === 'none'));
    page.assert(!value.dataKeys.includes('seed') && !value.dataKeys.includes('pairs'));
  });
  await page.check('Local WAV playback and one active recording', async () => {
    // Match a listener's real document interaction before Chrome permits play().
    await page.click('h1');
    // Mute only this browser check, preserving both file bytes and page behavior.
    await page.evaluate(`(async()=>{for(const a of document.querySelectorAll('audio'))a.muted=true;await document.querySelector('#audio-a').play()})()`);
    await page.waitFor(`document.querySelector('#audio-a').currentTime > 0`);
    await page.evaluate(`document.querySelector('#audio-b').play()`);
    await page.waitFor(`document.querySelector('#audio-b').currentTime > 0`);
    page.assert(await page.evaluate(`document.querySelector('#audio-a').paused`));
  });
  await page.check('Case selection pauses and updates both recordings', async () => {
    await page.select('#case', 'C0002');
    page.assert(await page.evaluate(`(() => {
      const data=JSON.parse(document.querySelector('#session-data').textContent);
      const item=data.cases.find(c=>c.id==='C0002');
      return ['A','B'].every(role=>{const a=document.querySelector('#audio-'+role.toLowerCase());return a.paused&&a.src===new URL(item.audio[role],location.href).href});
    })()`));
  });
}
