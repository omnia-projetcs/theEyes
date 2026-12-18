// Build the standalone preview and render the README galleries with the same module.
const fs = require("node:fs");
const path = require("node:path");
const os = require("node:os");
const {execFileSync, spawn} = require("node:child_process");
const {once} = require("node:events");
const {gzipSync} = require("node:zlib");

const root = path.resolve(__dirname, "..");
const html = path.join(root, ".visualizations/theeyes-avatar.html");
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), "theeyes-preview-"));

// Each row follows the corresponding enum in Avatar.h. Durations are in ms.
const groups = [
  [["idle","Idle",4200], ["wake","Wake",1000], ["listen","Listen",1300], ["think","Think",1800],
   ["speak","Speak",2450], ["work","Work",2500], ["success","Success",900], ["alarm","Alarm",1620],
   ["offline","Offline",1120], ["sleep","Sleep",1500], ["music","Music",1400], ["notification","Notification",1300],
   ["worried","Worried",1600], ["hot","Hot",1500], ["curious","Curious",2400], ["yawn","Yawn",2100]],
  [["clock","Clock",0], ["pending","Alarm set",0], ["ringing","Alarm ringing",720]],
  [["snow","Winter",5000], ["rain","Spring",5000], ["sun","Summer",5000], ["leaves","Autumn",5000]],
  [["santa","Santa",3000], ["elf","Elf",3000], ["swallows","Swallows",3000],
   ["squirrel","Squirrel",3000], ["reaper","Grim Reaper",3000]],
  [["cat","Butterfly",18000], ["nap","Nap",18000], ["wash","Wash",18000], ["stretch","Stretch",18000]],
  [["space","Space",60000], ["maze","Maze",60000], ["snake","Snake",60000], ["duel","Duel",60000],
   ["flight","Escadrille",60000], ["tower","Tour des fûts",60000], ["summit","Îles célestes",60000],
   ["flappy","Flappy Plume",60000], ["quest","Les Trois Astres",60000],
   ["astres","Les Trois Astres 3D",60000], ["fractal","Fractales",60000], ["rematch","Duel II",60000]]
];
const scenes = new Map(groups.flatMap((list, group) =>
  list.map(([key, title], index) => [key, {title, group, index}])));

function compile() {
  const wasm = path.join(tmp, "preview.wasm");
  execFileSync(process.env.WASI_CXX || "clang++", [
    "--target=wasm32-wasip1", "--sysroot=" + (process.env.WASI_SYSROOT || "/usr"),
    "-std=c++17", "-Os", "-fno-exceptions", "-fno-rtti", "-mexec-model=reactor",
    "-Wl,--strip-all,--export=render,--threads=1", "-Ifirmware/theEyes", "docs/preview.cpp",
    ...["Avatar", "ArcadeMaze", "ArcadeFlight", "ArcadeScenes", "ArcadeQuest", "ArcadeQuest3D",
        "ArcadeFractal"].map(name => "firmware/theEyes/" + name + ".cpp"),
    "-o", wasm
  ], {cwd: root, stdio: "inherit"});
  return fs.readFileSync(wasm);
}

async function build() {
  const wasm = compile();
  const {instance} = await WebAssembly.instantiate(wasm);
  const {memory, _initialize, render} = instance.exports;
  _initialize();
  for (const [group, list] of groups.entries()) {
    if (!render(group, list.length - 1, 0) || render(group, list.length, 0))
      throw Error("Preview group " + group + " no longer matches Avatar.h");
  }

  // Compose at LCD resolution before downsampling so one-pixel details survive.
  async function gallery(file, columns, diameter, frameMs, duration, tiles) {
    const cellW = diameter + 42, cellH = diameter + 64, scale = 360 / diameter;
    const width = columns * cellW + 16, height = Math.ceil(tiles.length / columns) * cellH + 10;
    const labels = [];
    const cells = tiles.map(([key, at, title], i) => {
      const x = 8 + cellW * (i % columns) + cellW / 2;
      const y = 16 + cellH * Math.floor(i / columns) + diameter / 2;
      labels.push("drawtext=font='DejaVu Sans':fontsize=17:fontcolor=0xe0eaec:text='" +
                  (title || scenes.get(key).title) + "':x=" + x + "-tw/2:y=" + (y + diameter / 2 + 16));
      return {x: x * scale, y: y * scale, at, key};
    });
    const still = file.endsWith(".png");
    const filters = "scale=" + width + ":" + height + ":flags=area," + labels.join(",") + (still ? "" :
      ",split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none");
    const encoder = spawn("ffmpeg", ["-v", "error", "-f", "rawvideo", "-pixel_format", "rgba",
      "-video_size", width * scale + "x" + height * scale, "-framerate", "1000/" + frameMs, "-i", "-",
      "-filter_complex_threads", "1", "-filter_complex", filters, "-threads", "1",
      ...(still ? ["-frames:v", "1", "-update", "1"] : ["-loop", "0"]), path.join(tmp, file)],
      {stdio: ["pipe", "ignore", "inherit"]});
    const finished = once(encoder, "close");
    for (let t = 0; t < duration; t += frameMs) {
      const frame = new Uint32Array(width * height * scale * scale).fill(0xff181610);
      for (const {x, y, at, key} of cells) {
        const [id, ms, seed = 0] = at ? at(t) : [key, t];
        const scene = scenes.get(id);
        const ptr = render(scene.group, scene.index, ms, seed);
        if (!ptr) throw Error("Unknown scene " + id);
        const pixels = new Uint32Array(memory.buffer, ptr, 360 * 360);
        const rim = 180 + 4 * scale;
        for (let v = -rim; v <= rim; ++v) {
          for (let u = -rim; u <= rim; ++u) {
            const r2 = u * u + v * v;
            if (r2 > rim * rim) continue;
            frame[(y + v) * width * scale + x + u] = r2 >= 180 * 180
              ? 0xff413f32 : pixels[(v + 180) * 360 + u + 180];
          }
        }
      }
      if (!encoder.stdin.write(Buffer.from(frame.buffer))) await once(encoder.stdin, "drain");
    }
    encoder.stdin.end();
    if ((await finished)[0] !== 0) throw Error("FFmpeg failed for " + file);
    console.log(file, width, height, Math.ceil(duration / frameMs), "frames");
  }

  const sample = [0, 575, 650, 540, 860, 580, 465, 135, 1100, 1490, 600, 650, 400, 440, 600, 1050];
  const row = group => groups[group].map(([key]) => [key]);
  const captions = {listen: "Listening", think: "Thinking", speak: "Speaking", work: "Working", alarm: "Alarm state"};
  await gallery("avatar-states.png", 4, 180, 100, 1, row(0).map(([id], i) => [id, () => [id, sample[i]], captions[id]]));
  await gallery("voice-animations.gif", 3, 180, 60, 3900, [
    ["listen", null, "Listening"], ["think", null, "Thinking"],
    ["speak", t => ["speak", t % 2450], "Speaking"]
  ]);
  await gallery("clock-animations.gif", 3, 180, 100, 5000, [...row(2), ["pending"], ["ringing"]]);
  await gallery("clock-visitors.gif", 5, 180, 60, 3000, row(3));
  await gallery("clock-cat.gif", 2, 360, 100, 18000, row(4).map(([key]) =>
    [key, t => [key, (t + 6800) % 18000]]));
  await gallery("arcade-demos.gif", 3, 180, 80, 8000, ["space", "maze", "snake"].map(id =>
    [id, t => [id, t + 1200]]));
  // Four matchups, the aircraft boss, the guardian and the six islands.
  await gallery("arcade-companion.gif", 4, 180, 80, 14400, [
    ["duel", t => [t < 7200 ? "duel" : "rematch",
      [1600, 40200, 17400, 55700][Math.floor(t / 3600)] + t % 3600]],
    ["flight", t => ["flight", t < 4800 ? 12000 + t : 45100 + t]],
    ["tower", t => ["tower", t + 30000]],
    ["summit", t => ["summit", [700, 11000, 20700, 30500, 40800, 56500][Math.floor(t / 2400)] + t % 2400]]
  ]);
  await gallery("flappy-plume.gif", 3, 180, 60, 6000, [
    ["flappy", t => ["flappy", t + 800], "Day"],
    ["flappy", t => ["flappy", t + 27000], "Sunset"],
    ["flappy", t => ["flappy", t + 53600], "Night"]
  ]);
  // Keep the native detail for each encounter, the slam and the combined strike.
  await gallery("les-trois-astres.gif", 1, 360, 60, 16200, [
    ["quest", t => ["quest", t < 9000 ? [1070, 11500, 21700, 28500, 40700][Math.floor(t / 1800)]
        + t % 1800 : 52200 + (t - 9000)]]
  ]);

  // Keep the draw, contact and recovery of each attack in the same take.
  const attacks = [3700, 11040, 18250, 20100, 28500, 36600, 39600, 40900];
  const finish = attacks.length * 1620;
  await gallery("les-trois-astres-3d.gif", 1, 360, 60, finish + 7200, [
    ["astres", t => ["astres", t < finish ? attacks[Math.floor(t / 1620)] + t % 1620
        : 52200 + (t - finish)]]
  ]);

  // Fixed examples for the gallery. The interactive player rolls its own seed.
  await gallery("fractales.gif", 3, 180, 60, 6600, [
    ["fractal", t => ["fractal", t + 1200, 0], "Julia"],
    ["fractal", t => ["fractal", t + 900, 10], "Cristaux"],
    ["fractal", t => ["fractal", t + 1700, 14], "Rosaces"]
  ]);

  const source = fs.readFileSync(html, "utf8");
  const marker = /(<script id="firmware" type="application\/json">)[\s\S]*?(<\/script>)/;
  if (!marker.test(source)) throw Error("Missing firmware block in " + html);
  const data = JSON.stringify({groups, wasm: gzipSync(wasm, {level: 9}).toString("base64")});
  for (const file of fs.readdirSync(tmp).filter(f => /\.(gif|png)$/.test(f)))
    fs.copyFileSync(path.join(tmp, file), path.join(__dirname, "images", file));
  fs.writeFileSync(html, source.replace(marker, "$1\n" + data + "\n$2"));
}

build().finally(() => fs.rmSync(tmp, {recursive: true})).catch(error => {
  console.error(error);
  process.exitCode = 1;
});
