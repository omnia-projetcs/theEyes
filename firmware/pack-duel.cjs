// Rebuild the ROM atlas from the supplied PNG sheets. Only the chosen poses are
// packed. No PNG decoding, scaling or frame allocation is needed on the ESP32.
const fs = require("node:fs");
const path = require("node:path");
const sharp = require("sharp");
const sources = require("./duel-poses.cjs");
sharp.concurrency(1);
sharp.cache(false);

const directory = path.join(__dirname, "../capcom/v1");
const files = fs.readdirSync(directory);
const motions = ["Idle", "Jab", "Cross", "High", "Sweep", "Flight", "Guard", "Hurt", "Win", "Special"];

async function pack(source) {
  const {id, name, left: mirror, height, face} = source;
  const matches = files.filter(f => f.endsWith(" - " + name + ".png"));
  if (matches.length !== 1) throw Error("Expected one PNG for " + name);
  const {data: raw, info: {width: w, height: h}} = await sharp(path.join(directory, matches[0]))
    .ensureAlpha().raw().toBuffer({resolveWithObject: true});
  const rects = new Map();
  const palette = [];
  for (const motion of motions) {
    if (!(source[motion]?.length >= 2)) throw Error(id + " needs multiple frames for " + motion);
    for (const rect of source[motion]) {
      if (rects.has(rect.join())) continue;
      const [x, y, width, height] = rect;
      if (x < 0 || y < 0 || width <= 0 || height <= 0 || x + width > w || y + height > h)
        throw Error(id + " outside sheet: " + rect);
      rects.set(rect.join(), rect);
      for (let v = y; v < y + height; ++v) {
        for (let u = x; u < x + width; ++u) {
          const i = (v * w + u) * 4;
          if (!raw[i + 3]) continue;
          const rgb = raw.readUIntBE(i, 3);
          if (source.background?.includes(rgb)) raw[i + 3] = 0;
          else if (!palette.includes(rgb)) palette.push(rgb);
        }
      }
    }
  }
  // Palette indices start at 'A', with one extra colour for the outline.
  if (!palette.length || palette.length > 61) throw Error(id + " has an invalid palette");
  const colors = palette.map(c => [c >> 16, (c >> 8) & 255, c & 255]);

  // Area-sample each texel, then choose the closest colour in the original palette.
  function raster(x0, y0, sw, sh, dw, dh) {
    const dx = sw / dw, dy = sh / dh;
    let data = "";
    for (let y = 0; y < dh; ++y) {
      let line = "";
      const top = y0 + y * dy, bottom = top + dy;
      for (let x = 0; x < dw; ++x) {
        const left = x0 + x * dx, right = left + dx;
        let alpha = 0, r = 0, g = 0, b = 0;
        for (let v = Math.floor(top); v < Math.min(h, bottom); ++v) {
          for (let u = Math.floor(left); u < Math.min(w, right); ++u) {
            const index = (v * w + u) * 4;
            const coverage = (Math.min(u + 1, right) - Math.max(u, left))
              * (Math.min(v + 1, bottom) - Math.max(v, top)) * raw[index + 3];
            alpha += coverage;
            r += raw[index] * coverage;
            g += raw[index + 1] * coverage;
            b += raw[index + 2] * coverage;
          }
        }
        let best = Infinity, pixel = ".";
        if (alpha >= dx * dy * 110) {
          for (let i = 0; i < colors.length; ++i) {
            const [red, green, blue] = colors[i];
            const d = (r / alpha - red) ** 2 + (g / alpha - green) ** 2 + (b / alpha - blue) ** 2;
            if (d < best) {
              best = d;
              pixel = String.fromCharCode(65 + i);
            }
          }
        }
        line += pixel;
      }
      data += mirror ? [...line].reverse().join("") : line;
    }
    return data;
  }

  const scale = height / source.Idle[0][3];
  const outline = String.fromCharCode(65 + palette.length);
  palette.push(0x110e24);
  const literal = s => s.match(/.{1,120}/g).map(row => "    " + JSON.stringify(row)).join("\n");
  const code = [];
  const frames = new Map();
  for (const [key, rect] of rects) {
    const width = Math.round(rect[2] * scale), rows = Math.round(rect[3] * scale);
    const image = raster(...rect, width, rows);
    const stride = width + 2;
    const pixels = Array(stride * (rows + 2)).fill(".");
    // Anchor the body to the stage, independently of outstretched hands or feet.
    const mass = Array(width).fill(0);
    for (let i = 0; i < image.length; ++i) {
      if (image[i] === ".") continue;
      const k = (1 + Math.floor(i / width)) * stride + i % width + 1;
      pixels[k] = image[i];
      ++mass[i % width];
      for (const neighbor of [k - 1, k + 1, k - stride, k + stride])
        if (pixels[neighbor] === ".") pixels[neighbor] = outline;
    }
    const total = mass.reduce((a, b) => a + b);
    if (!total || rows > 75 || stride > 150) throw Error(id + " invalid pose: " + key);
    let pivot = 0, sum = 0;
    while (sum < total / 2) sum += mass[pivot++];
    // Measure the tip of the extended limb in the last few columns. The
    // renderer uses its height for both the jump arc and the impact spark.
    let sumY = 0, count = 0;
    for (let i = 0; i < pixels.length; ++i) {
      if (i % stride < stride - 5 || pixels[i] === ".") continue;
      sumY += rows + 1 - Math.floor(i / stride);
      ++count;
    }
    if (!count) throw Error(id + " has no leading edge: " + key);
    const label = id + frames.size;
    code.push("constexpr char " + label + "[] =\n" + literal(pixels.join("")) + ";");
    frames.set(key, "{" + [label, stride, rows + 2, pivot, Math.round(sumY / count)].join(", ") + "}");
  }

  const [x, y, size] = face, [sx, sy, sw, sh] = source.Idle[0];
  if (x < 0 || y < 0 || size <= 0 || x + size > sw || y + size > sh)
    throw Error(id + " portrait outside first stance");
  code.push("constexpr char face" + id + "[] =\n" + literal(raster(sx + x, sy + y, size, size, 24, 24)) + ";");
  code.push("constexpr uint32_t colors" + id + "[] = {" + palette.map(c => "0x" + c.toString(16)).join(", ") + "};");
  const clips = motions.map(motion => {
    const values = source[motion].map(rect => frames.get(rect.join()));
    const label = id + motion;
    code.push("constexpr Frame " + label + "[] = {" + values.join(", ") + "};");
    return "{" + label + ", " + values.length + "}";
  });
  console.log(id, frames.size, "poses,", palette.length, "colours");
  return {code: code.join("\n"), entry: "    {colors" + id + ", face" + id + ", " + palette.length
    + ", {" + clips.join(", ") + "}}"};
}

(async () => {
  const cast = [];
  for (const source of sources) cast.push(await pack(source));
  const result = [
    "#pragma once", "", "// Generated by firmware/pack-duel.cjs from capcom/v1.",
    "#include <stdint.h>", "", "namespace DuelSprites {",
    "enum Hero { " + sources.map(s => s.id).join(", ") + ", HeroCount };",
    "enum class Motion { " + motions.join(", ") + ", Count };",
    "struct Frame { const char *pixels; uint8_t width, height, pivot, tip; };",
    "struct Clip { const Frame *frames; uint8_t count; };",
    "struct Character {", "    const uint32_t *palette;", "    const char *face;", "    uint8_t colorCount;",
    "    Clip moves[static_cast<int>(Motion::Count)];", "};", "",
    ...cast.map(c => c.code), "constexpr Character characters[] = {", cast.map(c => c.entry).join(",\n"), "};", "}", ""
  ].join("\n");
  fs.writeFileSync(path.join(__dirname, "theEyes/DuelSprites.h"), result);
})().catch(err => { console.error(err); process.exitCode = 1; });
