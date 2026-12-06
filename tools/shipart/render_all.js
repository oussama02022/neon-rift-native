// node render_all.js <svg_dir> <png_dir> [size] — renders every *.svg in the folder.
const { chromium } = require('playwright'); const fs = require('fs');
(async () => {
  const size = +(process.argv[4] || 384), b = await chromium.launch(), p = await b.newPage({ viewport: { width: size, height: size } });
  fs.mkdirSync(process.argv[3], { recursive: true });
  for (const f of fs.readdirSync(process.argv[2]).filter(f => f.endsWith('.svg'))) {
    await p.setContent('<html><body style="margin:0;background:transparent">' + fs.readFileSync(process.argv[2] + '/' + f, 'utf8') + '</body></html>');
    await p.screenshot({ path: process.argv[3] + '/' + f.replace('.svg', '.png'), omitBackground: true, clip: { x: 0, y: 0, width: size, height: size } });
  }
  await b.close();
})();
