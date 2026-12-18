// Serve build/web/standalone with both boards. See README.md.
const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const { chromium } = require("playwright-core");

const base = process.argv[2] || "http://127.0.0.1:8126/";
const boardUrl = board => new URL(board + "/", base);
const delay = 850;

async function exercise(browser, board, viewport) {
  const url = boardUrl(board);
  const page = await browser.newPage({ viewport, hasTouch: true });
  const errors = [];
  const assets = new Map();
  page.on("request", request => {
    const url = new URL(request.url());
    assets.set(url.pathname, url.searchParams.get("v"));
  });
  page.on("pageerror", error => errors.push(error.message));
  page.on("console", msg => {
    if (msg.type() === "error") errors.push(msg.text());
  });
  await page.goto(url.href);
  assert.equal(await page.title(), board === "tab5x" ? "M5Tab5X User Demo" : "M5Tab5 User Demo");
  const canvas = page.locator("canvas");
  assert.equal(await canvas.count(), 1);
  const box = await canvas.boundingBox();
  assert.ok(box.width > 0 && Math.abs(box.width / box.height - 16 / 9) < 0.01);
  const xy = (x, y) => [box.x + box.width * x / 1280, box.y + box.height * y / 720];
  const tap = (x, y) => page.touchscreen.tap(...xy(x, y));
  const click = (x, y) => page.mouse.click(...xy(x, y));
  const pixels = (x, y, w = 1, h = 1) => canvas.evaluate((c, rect) => {
    const bytes = c.getContext("2d").getImageData(...rect).data;
    return Array.from(bytes);
  }, [x, y, w, h]);

  // Sample the rightmost icon edge. Flat fills match before the window has landed.
  const bg = readFileSync(`${__dirname}/../../app/assets/images/${board}/launcher_bg.1280x720.rgb565`);
  const sample = (x, y) => bg.readUInt16LE((y * 1280 + x) * 2);
  const home = () => page.waitForFunction(([paper, button, ap, gpio]) => {
    const ctx = document.querySelector("canvas").getContext("2d");
    const pixel = (x, y) => {
      const [r, g, b] = ctx.getImageData(x, y, 1, 1).data;
      return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3);
    };
    return pixel(0, 0) === paper && pixel(1253, 43) === button &&
      pixel(395, 151) === ap && pixel(206, 325) === gpio;
  }, [sample(0, 0), sample(1253, 43), sample(395, 151), sample(206, 325)], { timeout: 10000 });
  await home();
  const imu = () => pixels(946, 503, 133, 114);
  const level = await imu();
  await page.waitForTimeout(350);
  assert.deepEqual(await imu(), level, "standalone IMU should stay level");
  const revision = file => assets.get(new URL(file, url).pathname);
  assert.ok(revision("app.wasm"));
  assert.equal(revision("app.js"), revision("app.wasm"));
  assert.equal(await page.locator("button").count(), 0);
  assert.ok(!assets.has(new URL("startup_sfx.mp3", url).pathname));
  const corner = await pixels(1100, 5, 170, 85);
  const original = await pixels(385, 150, 24, 12);

  const behindBall = await pixels(820, 250, 16, 16);
  await tap(899, 527);
  await page.waitForTimeout(delay);
  assert.deepEqual(await pixels(820, 250, 16, 16), behindBall, "the blue IMU symbol opened the panel");
  const dot = await pixels(1011, 558);
  await tap(1011, 558);
  await page.waitForFunction(dot => {
    const ctx = document.querySelector("canvas").getContext("2d");
    return ctx.getImageData(827, 254, 1, 1).data.every((v, i) => v === dot[i]) &&
      ctx.getImageData(696, 177, 1, 1).data[2] > 225;
  }, dot, { timeout: 5000 });
  // Allow the last ball and the card spring to return to their resting sizes.
  await page.waitForTimeout(400);
  const pink = await pixels(827, 254);
  assert.ok(pink[0] > 225 && pink[1] < 115 && pink[2] > 125);
  const fieldColor = (await pixels(690, 149)).slice(0, 3);
  assert.ok(fieldColor.every(c => c >= 23 && c < 30), "expected a charcoal IMU field");
  const field = async () => Buffer.from(await pixels(583, 121, 600, 270));
  const still = await field();
  await page.waitForTimeout(250);
  assert.ok(still.equals(await field()), "a level tablet should keep the balls still");
  await page.mouse.move(...xy(827, 254));
  await page.mouse.down();
  await page.mouse.move(...xy(967, 214), { steps: 5 });
  await page.mouse.up();
  await page.waitForTimeout(300);
  assert.ok(!still.equals(await field()), "a flick should move the balls");
  await tap(30, 30);
  await home();

  // Each chip opens the same panel. Only the live readouts should change.
  let identity;
  for (const [x, y] of [[640, 523], [810, 520], [810, 567]]) {
    await tap(x, y);
    await page.waitForTimeout(delay);
    const [r, g, b] = await pixels(644, 132);
    assert.ok(g > 190 && g > b && b > r, "missing free PSRAM bar");
    const title = await pixels(386, 222, 176, 72);
    if (identity) assert.deepEqual(title, identity);
    identity = title;
    if (x === 640) {
      const uptime = () => pixels(748, 361, 148, 34);
      const start = await uptime();
      await page.waitForTimeout(1150);
      assert.notDeepEqual(await uptime(), start, "uptime should advance");
    }
    await tap(x, y);
    await home();
  }

  // Cancellation must not activate a control or strand the next touch.
  await page.mouse.move(...xy(331, 173));
  await page.mouse.down();
  await page.evaluate(() => window.dispatchEvent(new Event("blur")));
  await page.mouse.up();
  await page.waitForTimeout(180);
  assert.deepEqual(await pixels(385, 150, 24, 12), original);

  await tap(331, 173);
  await page.waitForTimeout(delay);
  const ap = await pixels(395, 151);
  assert.ok(Math.abs(ap[0] - 72) < 5 && Math.abs(ap[1] - 51) < 5 && Math.abs(ap[2] - 51) < 5);
  assert.deepEqual(await pixels(1100, 5, 170, 85), corner);
  const frozen = await pixels(780, 10, 56, 56);
  await page.waitForTimeout(300);
  assert.deepEqual(await pixels(780, 10, 56, 56), frozen);
  await tap(40, 40);
  await home();

  await click(1062, 132);
  await page.waitForTimeout(90);
  await click(40, 40);
  // Switch to GPIO before the RTC closing spring comes to rest.
  await click(1053, 245);
  await page.waitForTimeout(delay);
  const count = () => pixels(236, 248, 80, 32);
  const zero = await count();
  const low = await pixels(217, 321);
  assert.ok(Math.max(...low.slice(0, 3)) < 80, "LOW button must start dim");
  assert.deepEqual(await pixels(293, 321), low);
  await tap(250, 325);
  await page.waitForTimeout(120);
  const high = await pixels(217, 321);
  const [red, green, blue] = high;
  assert.ok(red > 180 && red > Math.max(green, blue) + 80 && Math.abs(green - blue) < 16,
    "HIGH button must be red");
  assert.deepEqual(await pixels(293, 321), high);
  const one = await count();
  assert.notDeepEqual(one, zero);
  const before = await pixels(585, 122, 56, 40);
  await page.mouse.move(...xy(740, 540));
  await page.mouse.down();
  await page.mouse.move(...xy(740, 150), { steps: 6 });
  await page.mouse.up();
  await page.waitForTimeout(120);
  assert.notDeepEqual(await pixels(585, 122, 56, 40), before);
  assert.deepEqual(await count(), one);
  assert.deepEqual(await pixels(217, 321), high);
  await tap(293, 321);
  await page.waitForTimeout(120);
  assert.deepEqual(await pixels(217, 321), low);
  assert.deepEqual(await count(), zero);
  await tap(442, 326);
  await home();

  await tap(594, 660);
  await page.waitForTimeout(delay);
  const rail = () => pixels(859, 260, 1, 322);
  const top = await rail();
  const name = () => pixels(395, 386, 48, 24);
  const prefix = await name();
  await page.mouse.move(...xy(720, 400));
  await page.mouse.down();
  await page.mouse.move(...xy(470, 360), { steps: 6 });
  await page.mouse.up();
  await page.waitForTimeout(400);
  assert.notDeepEqual(await name(), prefix, "horizontal drag must reveal more of the filename");
  assert.deepEqual(await rail(), top);
  await page.mouse.move(...xy(640, 530));
  await page.mouse.down();
  await page.mouse.move(...xy(645, 385), { steps: 6 });
  await page.mouse.up();
  await page.waitForTimeout(100);
  assert.notDeepEqual(await rail(), top, "SD directory must scroll");
  await page.mouse.down();
  await page.waitForTimeout(60);
  const caught = await rail();
  await page.waitForTimeout(120);
  assert.deepEqual(await rail(), caught, "a new press must stop the list");
  await page.mouse.up();
  await tap(40, 40);
  await home();

  // Compare the two live mic traces and the speaker's noise floor with playback.
  const waveform = (x, y) => canvas.evaluate((c, [x, y]) => {
    const data = c.getContext("2d").getImageData(x - 110, y - 50, 220, 100).data;
    const peaks = Array(220).fill(0);
    for (let i = 0; i < data.length; i += 4) {
      if (data[i + 1] < 180 || data[i] > 120) continue;
      const col = (i / 4) % 220;
      peaks[col] = Math.max(peaks[col], Math.abs(Math.floor(i / 880) - 50));
    }
    return peaks;
  }, [x, y]);
  await tap(486, 49);
  await page.waitForTimeout(delay);
  const left = await waveform(236, 143);
  assert.ok(Math.max(...left) > 5);
  assert.notDeepEqual(left, await waveform(505, 143), "left and right microphones are independent");
  await page.waitForTimeout(150);
  assert.notDeepEqual(left, await waveform(236, 143), "microphone samples should keep changing");
  await tap(40, 40);
  await home();

  await tap(865, 639);
  await page.waitForTimeout(delay);
  const speaker = async () => (await waveform(816, 459)).reduce((a, b) => a + b, 0);
  const quiet = await speaker();
  assert.ok(quiet > 0);
  const label = () => pixels(981, 454, 60, 44);
  const play = await label();
  const fill = await pixels(1011, 440);
  assert.ok(fill[1] > 180 && fill[0] < 80);
  await tap(1011, 476);
  await page.waitForTimeout(250);
  assert.ok(await speaker() > 2 * quiet, "playback should rise above the noise floor");
  assert.notDeepEqual(await label(), play);
  assert.deepEqual(await pixels(1011, 440), fill);
  await tap(1011, 476);
  await page.waitForTimeout(250);
  assert.ok(await speaker() < 2 * quiet, "stopping should restore the noise floor");
  assert.deepEqual(await label(), play);
  assert.deepEqual(await pixels(1011, 440), fill);
  await tap(40, 40);
  await home();
  assert.deepEqual(errors, []);
  console.log(board, "passed", viewport);
  await page.close();
}

// The spring still crosses its target after the card edges stop moving.
// Sample outside the left edge to exclude the card content and simulated meters.
async function checkShadows(browser, url, reference) {
  // Reduced motion uses the original rectangular card on the same board.
  const reducedMotion = reference ? "no-preference" : "reduce";
  const page = await browser.newPage({ viewport: { width: 1280, height: 720 }, reducedMotion });
  await page.addInitScript(() => {
    let now = 0, callbacks = [];
    performance.now = () => now;
    window.requestAnimationFrame = callback => callbacks.push(callback);
    window.hasFrame = () => callbacks.length > 0;
    window.advance = delta => {
      now += delta;
      for (const callback of callbacks.splice(0)) callback(now);
    };
  });
  await page.goto(url);
  await page.waitForFunction(() => window.hasFrame(), null, { polling: 20 });
  const advance = steps => page.evaluate(deltas => deltas.forEach(window.advance), steps);
  // Only the full-motion preview adds the 400 ms suffix flight.
  await advance([0, 450]);
  const hasBlue = () => page.evaluate(() => {
    const ctx = document.querySelector("canvas").getContext("2d");
    const pixels = ctx.getImageData(680, 300, 600, 110).data;
    return pixels.some((v, i) => i % 4 === 2 && v > pixels[i - 2] + 50);
  });
  assert.equal(await hasBlue(), !reference, "the suffix should wait for TAB unless motion is reduced");
  if (reference) {
    await advance([100]);
    assert.ok(await hasBlue(), "the suffix did not fly in");
    await advance([300]);
  }
  await advance([300]);
  if (reference) await advance([450]);
  assert.ok(await page.evaluate(() => {
    const [r, g] = document.querySelector("canvas").getContext("2d").getImageData(1180, 11, 1, 1).data;
    return r > 140 && g < 115;
  }), "home did not appear on time");
  // The moving preview should already contain the free-memory bars.
  await page.mouse.click(640, 523);
  await advance([0, ...Array(12).fill(16)]);
  assert.ok(await page.evaluate(() => {
    const ctx = document.querySelector("canvas").getContext("2d");
    const pixels = ctx.getImageData(560, 80, 360, 280).data;
    let mint = 0;
    for (let i = 0; i < pixels.length; i += 4) {
      const r = pixels[i], g = pixels[i + 1], b = pixels[i + 2];
      if (g > 190 && g > b + 20 && b > r + 50) ++mint;
    }
    return mint > 100;
  }), "P4 preview has no memory readings during opening");
  await page.mouse.click(35, 35);
  await advance([100, 800, 32]);
  // The empty snapshot stays in place while the balls pop in over it.
  const channel = (x, y, i = 0) => page.evaluate(([x, y, i]) =>
    document.querySelector("canvas").getContext("2d").getImageData(x, y, 1, 1).data[i], [x, y, i]);
  await page.mouse.click(1011, 558);
  await advance([0, 240]);
  assert.ok(await channel(827, 254) < 30, "ball visible in the opening snapshot");
  await advance([80, 60]);
  const pink = await channel(827, 254);
  const blue = await channel(1021, 203, 2);
  assert.ok(pink > 110 && pink < 170 && blue > 30 && blue < pink, "expected a staggered fade");
  assert.ok(await channel(667, 317, 1) < 30, "third ball appeared too early");
  assert.ok(await channel(884, 254) < 30, "pink ball grew too early");
  await advance([60]);
  assert.ok(await channel(889, 254) < 30, "pink ball overshot too early");
  await advance([55]);
  assert.ok(await channel(894, 254) < 30, "pink ball peaked too soon");
  await advance([55]);
  assert.ok(await channel(894, 254) > 220 && await channel(896, 254) < 30, "expected a gentle overshoot");
  await advance([70]);
  assert.ok(await channel(892, 254) > 220, "pink ball snapped back too quickly");
  await advance([80]);
  assert.ok(await channel(827, 254) >= 248 && await channel(696, 177, 2) > 225, "balls disappeared during rebound");
  const edge = await channel(892, 254);
  assert.ok(edge > 90 && edge < 200, "expected a smooth edge during the return");
  await advance([80]);
  assert.ok(await channel(892, 254) < 30, "pink ball did not spring back");
  await advance([220]);
  await page.mouse.click(1011, 558);
  await advance([0, 32]);
  assert.ok(await channel(827, 254) < 30, "ball visible in the closing skeleton");
  await advance([800, 32]);
  const edges = [
    ["RTC", 1062, 132, 454],
    ["SD", 594, 660, 317],
    ["Camera", 1238, 360, 381],
  ];
  const shadows = {};
  for (const [name, x, y, left] of edges) {
    const read = () => page.evaluate(left => {
      const ctx = document.querySelector("canvas").getContext("2d");
      return Array.from(ctx.getImageData(left - 24, 90, 20, 620).data);
    }, left).then(data => Buffer.from(data));
    const home = await read();
    await page.mouse.click(x, y);
    await advance(reference ? [0, ...Array(40).fill(16)] : [0, 920, 40]);
    const shadow = await read();
    assert.ok(!shadow.equals(home), name + " did not cast a shadow");
    shadows[name] = shadow;
    if (reference) {
      assert.ok(shadow.equals(reference[name]), name + " shadow differs from the original card");
      for (const frames of [4, 6, 10]) {
        await advance(Array(frames).fill(16));
        assert.ok(shadow.equals(await read()), name + " shadow flashed as the spring settled");
      }
    }
    await page.mouse.click(35, 35);
    await advance([100, 800, 32]);
    assert.ok(home.equals(await read()), name + " left a shadow on the home screen");
  }
  await page.close();
  return shadows;
}

(async () => {
  const browser = await chromium.launch({ channel: process.env.PLAYWRIGHT_CHANNEL });
  try {
    for (const board of ["tab5", "tab5x"]) {
      const url = boardUrl(board).href;
      const original = await checkShadows(browser, url);
      await checkShadows(browser, url, original);
      console.log(url, "original and directional shadows match");
    }
    await exercise(browser, "tab5x", { width: 1060, height: 510 });
    await exercise(browser, "tab5", { width: 430, height: 800 });
  } finally {
    await browser.close();
  }
})().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
