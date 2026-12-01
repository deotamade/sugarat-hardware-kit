// Builds cover assets from the browser project.
// Use compose-vinyl-mixes.py to render the master audio and pack the PCM.
const fs = require('node:fs');
const path = require('node:path');

const [browserPackage = 'playwright-core', browserExecutable] = process.argv.slice(2);
const { chromium } = require(browserPackage);
const web = path.resolve(__dirname, '../../vinyl-disc/dist');
const output = path.resolve(__dirname, '../main/assets');
const read = name => fs.readFileSync(path.join(web, name), 'utf8');

function replace(source, before, after) {
  if (!source.includes(before)) throw new Error('Browser asset source changed near ' + before);
  return source.replace(before, after);
}

async function main() {
  const browser = await chromium.launch({ executablePath: browserExecutable });
  try {
    const page = await browser.newPage({ deviceScaleFactor: 1 });
    const body = read('index.html').match(/<body[^>]*>([\s\S]*?)<\/body>/i)[1];
    await page.setContent(body.replace(/<script src="[^"]+"><\/script>/g, ''));
    await page.addScriptTag({ content: read('albums.js') });
    await page.addScriptTag({ content: read('audio.js') });
    let vinyl = read('vinyl.js');
    vinyl = replace(vinyl, 'function draw() {', 'function draw(layer) {');
    vinyl = replace(vinyl, '    ctx.fillRect(0, 0, 360, 360);', '    if (layer) ctx.clearRect(0, 0, 360, 360); else ctx.fillRect(0, 0, 360, 360);');
    vinyl = replace(vinyl, '    /* 1. Outer', '    if (layer !== "inner") {\n    /* 1. Outer');
    vinyl = replace(vinyl, '    /* 3. Inner', '    }\n    if (layer === "ring") { ctx.restore(); ctx.restore(); return; }\n    /* 3. Inner');
    vinyl = replace(vinyl, '    /* Crisp dark divider', '    if (layer === "inner") { ctx.restore(); ctx.restore(); return; }\n    /* Crisp dark divider');
    vinyl = replace(vinyl, '  requestAnimationFrame(frame);\n})();',
      '  window.bakeVinyl = (index, layer) => { albumIndex = index; draw(layer); };\n})();');
    await page.addScriptTag({ content: vinyl });
    const albums = await page.evaluate(() => VINYL_ALBUMS);
    fs.mkdirSync(output, { recursive: true });
    const pieces = [];
    for (let index = 0; index < albums.length; index++) {
      for (const layer of ['ring', 'inner']) {
        const bytes = await page.evaluate(({ index, layer }) => {
          window.bakeVinyl(index, layer);
          const context = document.querySelector('canvas').getContext('2d');
          const size = layer === 'ring' ? 360 : 280;
          const start = (360 - size) / 2;
          const { data } = context.getImageData(start, start, size, size);
          const packed = new Uint8Array(size * size * 3);
          for (let i = 0, j = 0; i < data.length; i += 4, j += 3) {
            packed[j] = (data[i] & 248) | (data[i + 1] >> 5);
            packed[j + 1] = ((data[i + 1] & 28) << 3) | (data[i + 2] >> 3);
            packed[j + 2] = data[i + 3];
          }
          let raw = '';
          for (let i = 0; i < packed.length; i += 8192) raw += String.fromCharCode(...packed.subarray(i, i + 8192));
          return btoa(raw);
        }, { index, layer });
        pieces.push(Buffer.from(bytes, 'base64'));
      }
    }
    fs.writeFileSync(path.join(output, 'vinyl_rgb565a.bin'), Buffer.concat(pieces));
    console.log('Embedded ' + albums.length + ' original covers.');
  } finally {
    await browser.close();
  }
}

main().catch(error => { console.error(error); process.exitCode = 1; });
