// node render.js <in.svg> <out.png> [size]  — renders a 384x384 SVG ship (nose +x) to a transparent PNG with Chromium (Playwright).
const { chromium } = require('playwright'); const fs = require('fs');
(async () => {
  const size = +(process.argv[4] || 384);
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: size, height: size } });
  await p.setContent('<html><body style="margin:0;background:transparent">' + fs.readFileSync(process.argv[2], 'utf8') + '</body></html>');
  await p.screenshot({ path: process.argv[3], omitBackground: true, clip: { x: 0, y: 0, width: size, height: size } });
  await b.close();
})();
