// Run against the self-contained Pages build. See the Web Build section of README.md.
const assert = require("node:assert/strict");
const { chromium } = require("playwright-core");

const base = process.argv[2] || "http://127.0.0.1:8125/pages/";

async function exercise(browser, software) {
  const viewport = software ? { width: 390, height: 844 } : { width: 1360, height: 830 };
  const page = await browser.newPage({ viewport, hasTouch: software, colorScheme: software ? "dark" : "light",
    reducedMotion: software ? "reduce" : "no-preference" });
  const errors = [];
  const assets = new Map();
  page.on("pageerror", error => errors.push(error.message));
  page.on("console", message => { if (message.type() === "error") errors.push(message.text()); });
  page.on("request", request => {
    const url = new URL(request.url());
    assets.set(url.pathname, url.searchParams.get("v"));
  });
  await page.addInitScript(software => {
    const getContext = HTMLCanvasElement.prototype.getContext;
    HTMLCanvasElement.prototype.getContext = function (type, ...args) {
      if (software && type === "webgl2") return null;
      const ctx = getContext.call(this, type, ...args);
      if (ctx) this.context = ctx;
      return ctx;
    };
    window.pixel = (canvas, x, y) => {
      const ctx = canvas?.context;
      if (!ctx) return [];
      x = Math.floor(x * canvas.width / 1280);
      y = Math.floor(y * canvas.height / 720);
      if (ctx.getImageData) return ctx.getImageData(x, y, 1, 1).data;
      const rgba = new Uint8Array(4);
      ctx.readPixels(x, canvas.height - y - 1, 1, 1, ctx.RGBA, ctx.UNSIGNED_BYTE, rgba);
      return rgba;
    };
  }, software);

  await page.goto(base);
  const tab5 = page.getByRole("button", { name: "Tab5", exact: true });
  const tab5x = page.getByRole("button", { name: "Tab5X" });
  const active = page.locator(".current canvas");
  const centered = name => page.waitForFunction(name => {
    const slot = document.querySelector(".current");
    if (!slot || document.querySelector("h1").textContent !== name ||
        document.querySelector('[aria-pressed="true"]').getAttribute("aria-label") !== name ||
        slot.querySelector("canvas").id !== "lcd-" + name.toLowerCase()) return false;
    const bounds = slot.getBoundingClientRect();
    return Math.abs(bounds.left + bounds.right - innerWidth) < .1;
  }, name, { timeout: 5000 });
  const upright = () => page.waitForFunction(() =>
    getComputedStyle(document.querySelector(".current .device")).transform === "none", null, { timeout: 2500 });
  const tap = async (x, y) => {
    const rect = await active.boundingBox();
    const coords = [rect.x + rect.width * x / 1280, rect.y + rect.height * y / 720];
    if (software) await page.touchscreen.tap(...coords);
    else await page.mouse.click(...coords);
  };
  const gpio = state => page.waitForFunction(state => {
    const [r, g, b] = window.pixel(document.querySelector(".current canvas"), 217, 321);
    if (state === "high") return r > 180 && r > Math.max(g, b) + 80;
    if (state === "low") return r > 10 && Math.max(r, g, b) < 80;
    return Math.min(r, g, b) > 175;
  }, state, { timeout: 5000 });

  const home = id => page.waitForFunction(id => {
    const c = document.getElementById("lcd-" + id);
    const [r, g] = window.pixel(c, 1180, 11);
    return r > 140 && g < 115 && window.pixel(c, 0, 0)[0] > 180;
  }, id, { timeout: 15000, polling: 100 });
  const checkBoard = async id => {
    await home(id);
    const revision = name => assets.get(new URL(id + "/app." + name, base).pathname);
    assert.ok(revision("js"));
    assert.equal(revision("wasm"), revision("js"));
    const gl = await page.locator("#lcd-" + id).evaluate(c => c.context instanceof WebGL2RenderingContext);
    assert.equal(gl, !software);
  };
  await checkBoard("tab5x");
  await centered("Tab5X");
  const neighbours = () => page.evaluate(() => [8, innerWidth - 8].map(x =>
    !!document.elementFromPoint(x, innerHeight / 2).closest(".slot:not(.current)")));
  assert.deepEqual(await neighbours(), [false, true]);
  await page.keyboard.press("ArrowLeft");
  assert.equal(await tab5x.getAttribute("aria-pressed"), "true");
  assert.equal(await page.locator("canvas").count(), 2);
  assert.equal(await page.locator("nav button").count(), 2);
  const github = page.getByRole("link", { name: /GitHub/ });
  assert.equal(await github.getAttribute("href"), "https://github.com/m5stack/M5Tab5-UserDemo");
  assert.equal(await github.getAttribute("target"), "_blank");
  const theme = page.locator("#theme");
  const checkTheme = async dark => {
    await page.waitForFunction(dark => getComputedStyle(document.documentElement).colorScheme ===
      (dark ? "dark" : "light"), dark, { timeout: 2000 });
    assert.equal(await theme.getAttribute("aria-label"), dark ? "Switch to light mode" : "Switch to dark mode");
    assert.equal(await theme.locator(dark ? ".sun" : ".moon").isVisible(), true);
  };
  await checkTheme(software);
  await page.emulateMedia({ colorScheme: software ? "light" : "dark" });
  await checkTheme(!software);
  const sidePose = () => page.locator(".slot:not(.current) .device").evaluate(e => getComputedStyle(e).transform);
  const parked = await sidePose();
  assert.equal(parked === "none", software);
  if (!software) {
    const pose = () => page.locator(".current .device").evaluate(e => getComputedStyle(e).transform);
    const before = await pose();
    await page.waitForTimeout(180);
    assert.notEqual(before, "none");
    assert.notEqual(before, await pose());
    await page.mouse.move(viewport.width / 2, viewport.height / 2);
  }
  await upright();
  assert.equal(await sidePose(), parked, "hover on the centre board moved its neighbour");
  const unstarted = async () => {
    assert.equal(await page.locator("#lcd-tab5").evaluate(c => !!c.context), false);
    assert.equal([...assets.keys()].some(path => path.startsWith(new URL("tab5/", base).pathname)), false);
  };
  await unstarted();
  const body = await page.locator(".current").boundingBox();
  const lcd = await active.boundingBox();
  assert.ok(Math.abs(body.width * 80 / 128 - body.height) < 1);
  assert.ok(Math.abs(lcd.width * 9 / 16 - lcd.height) < 1);
  assert.ok(Math.abs(lcd.width - body.width * 110.4 / 128) < 1);
  assert.ok(Math.abs(lcd.x - body.x - body.width * 8.8 / 128) < 1);
  if (software) {
    assert.ok(Math.abs(await active.evaluate(c => c.width) - lcd.width) < 1);
  } else {
    // The one-pixel blue trace should blend with the grey paper but stay distinct.
    const [r, g, b] = await active.evaluate(c => Array.from(window.pixel(c, 500, 519)));
    assert.ok(r > 20 && r < 110 && b > g && g > r, "missing or overfiltered LCD trace");
    // Count uploads, not elapsed time. The test browser may use a software GPU.
    await active.evaluate(c => {
      const gl = c.context;
      c.fullUploads = 0;
      for (const [name, width] of [["texImage2D", 3], ["texSubImage2D", 4]]) {
        const upload = gl[name].bind(gl);
        gl[name] = (...args) => {
          if (args[width] === 1280 && args[width + 1] === 720) ++c.fullUploads;
          return upload(...args);
        };
      }
      c.closest(".lcd").addEventListener("pointerup", () => { c.fullUploads = 0; }, { once: true });
    });
  }

  await tap(1053, 245);
  await gpio("low");
  await page.waitForTimeout(600);
  if (!software) {
    assert.equal(await active.evaluate(c => c.fullUploads), 1, "GPIO should upload the frozen home once");
  }
  await tap(250, 325);
  await gpio("high");

  // Switching the surrounding page must leave the running device untouched.
  if (software) await theme.tap();
  else await theme.click();
  await checkTheme(software);
  await centered("Tab5X");
  await gpio("high");
  await theme.press("Enter");
  await checkTheme(!software);
  await page.emulateMedia({ colorScheme: software ? "dark" : "light" });
  await checkTheme(software);

  if (software) {
    await tab5.tap();
    await centered("Tab5");
    await checkBoard("tab5");
    await upright();
    const session = await page.context().newCDPSession(page);
    for (const [type, x] of [["touchStart", 80], ["touchMove", 160], ["touchMove", 230], ["touchEnd"]]) {
      await session.send("Input.dispatchTouchEvent", { type, touchPoints: x ? [{ x, y: 110 }] : [] });
    }
  } else {
    const swipe = async y => {
      await page.mouse.move(850, y);
      await page.mouse.down();
      await page.mouse.move(480, y, { steps: 6 });
      await page.mouse.up();
    };
    await swipe(425);
    await centered("Tab5X");
    await gpio("high");
    await unstarted();
    await swipe(75);
    await centered("Tab5");
    await checkBoard("tab5");
    assert.deepEqual(await neighbours(), [true, false]);
    await page.keyboard.press("ArrowRight");
    assert.equal(await tab5.getAttribute("aria-pressed"), "true");
    await gpio("home");
    await page.mouse.click(8, viewport.height / 2);
    await centered("Tab5X");
    await tab5.click();
    await page.waitForTimeout(90);
    await tab5x.click();
    await centered("Tab5X");
    await page.keyboard.press("ArrowRight");
    await centered("Tab5");
    await page.keyboard.press("ArrowLeft");
  }
  await centered("Tab5X");
  await gpio("high");
  if (!software) {
    assert.equal(await active.evaluate(c => c.context.getError()), 0);
    await active.evaluate(c => c.context.getExtension("WEBGL_lose_context").loseContext());
    await page.waitForFunction(() =>
      document.querySelector(".current canvas").context instanceof CanvasRenderingContext2D);
    await gpio("high");
    await page.mouse.move(viewport.width / 2, viewport.height / 2);
    await upright();
    await tap(250, 325);
  } else {
    // Find the button on the tilted screen before a finger has had a chance to steady it.
    await page.emulateMedia({ reducedMotion: "no-preference" });
    await page.waitForTimeout(650);
    const point = await page.locator(".current .lcd").evaluate(screen => {
      const marker = document.createElement("div");
      marker.style.cssText = "position:absolute;left:19.53125%;top:45.13889%";
      screen.append(marker);
      const { x, y } = marker.getBoundingClientRect();
      marker.remove();
      return [x, y];
    });
    await page.touchscreen.tap(...point);
    await upright();
  }
  await gpio("low");

  // Keep the two tablets and their controls together on large monitors.
  if (!software) {
    const layout = async (width, height) => {
      await page.setViewportSize({ width, height });
      return page.evaluate(async () => {
        // The resize handler measures the new layout. The next tick positions both slots.
        await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
        const bounds = selector => document.querySelector(selector).getBoundingClientRect();
        const tablet = bounds(".current");
        return {
          widths: [...document.querySelectorAll(".slot")].map(s => s.offsetWidth),
          font: getComputedStyle(document.querySelector("h1")).fontSize,
          dot: getComputedStyle(document.querySelector("nav button"), "::before").width,
          peek: innerWidth - bounds(".slot:not(.current)").left,
          above: tablet.top - bounds("h1").bottom, below: bounds("nav").top - tablet.bottom
        };
      });
    };
    const { peek, ...desktop } = await layout(1920, 1080);
    const { peek: widePeek, ...wide } = await layout(3840, 2160);
    assert.deepEqual(wide, desktop);
    assert.ok(peek > 100 && widePeek > peek && widePeek <= desktop.widths[0] / 3, `peek: ${peek} / ${widePeek}`);
    assert.deepEqual(desktop.widths, [1024, 1024]);
    assert.ok(desktop.above > 0 && desktop.above < 72 && desktop.below > 0 && desktop.below < 72);
  } else {
    await page.setViewportSize({ width: 844, height: 390 });
    await page.waitForFunction(() => {
      const c = document.querySelector(".current canvas");
      return c.width === c.clientWidth && c.width > 300;
    });
    await gpio("low");
    const bar = await page.locator(".actions").boundingBox();
    assert.ok(bar.y + bar.height < (await page.locator(".current").boundingBox()).y);
  }
  assert.deepEqual(errors, []);
  await page.close();
  console.log(software ? "Canvas 2D, touch and reduced motion passed" :
    "WebGL 2, hover, switching, interrupted motion and recovery passed");
}

(async () => {
  const browser = await chromium.launch({ args: ["--enable-unsafe-swiftshader"] });
  try {
    await exercise(browser, false);
    await exercise(browser, true);
  } finally {
    await browser.close();
  }
})().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
