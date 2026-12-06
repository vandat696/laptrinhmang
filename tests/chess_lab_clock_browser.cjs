/* Browser checks for C-authoritative clocks and winner dialogs. */
const assert = require("node:assert/strict");
const path = require("node:path");
const { chromium } = require(
  process.env.PLAYWRIGHT_MODULE ||
    "../build/browser-qa/node_modules/playwright-core",
);
const base = process.env.CHESS_LAB_URL || "http://127.0.0.1:8020/lab";
(async function () {
  const browser = await chromium.launch({ channel: "msedge", headless: true });
  const errors = [];
  try {
    const context = await browser.newContext({
      viewport: { width: 1365, height: 1100 },
      locale: "vi-VN",
    });
    const page = await context.newPage();
    page.on("pageerror", function (error) {
      errors.push(error.message);
    });
    const ready = async function () {
      await page.waitForFunction(function () {
        return (
          document.querySelectorAll("#board .square").length === 64 &&
          document.getElementById("board").getAttribute("aria-busy") === "false"
        );
      });
    };
    const closeResult = async function () {
      if (await page.locator("#result-dialog").evaluate((e) => e.open))
        await page.click("#result-close");
    };
    const start = async function (minutes) {
      await closeResult();
      await page.fill("#time-minutes", String(minutes));
      await page.click("#start-game");
      await ready();
    };
    const scenario = async function (name) {
      await closeResult();
      await page.selectOption("#scenario", name);
      await ready();
    };
    const move = async function (from, to) {
      await page.click("#sq-" + from);
      await page.click("#sq-" + to);
      await ready();
    };
    await page.goto(base);
    await ready();
    assert.equal(await page.locator("#time-minutes").inputValue(), "20");
    assert.equal(await page.locator("#clock-black").innerText(), "20:00");
    assert.equal(await page.locator("#clock-white-card.active").count(), 1);
    assert.equal(await page.locator("#clock-black-card.active").count(), 0);

    // Real six-second C deadline: no mocked Date/performance or fake server.
    await start(0.1);
    assert.equal(await page.locator("#clock-black").innerText(), "00:06");
    await page.waitForSelector("#result-dialog[open]", { timeout: 12000 });
    assert.match(
      await page.locator("#result-title").innerText(),
      /Đen chiến thắng/,
    );
    assert.match(
      await page.locator("#result-reason").innerText(),
      /Trắng đã hết thời gian/,
    );
    assert.equal(await page.locator("#clock-white").innerText(), "00:00");
    assert.equal(await page.locator(".clock-card.active").count(), 0);
    await closeResult();
    const endedBoard = await page.locator("#board").innerHTML();
    await page.click("#sq-e2");
    assert.equal(await page.locator("#board").innerHTML(), endedBoard);
    assert.equal(await page.locator("#feedback").isHidden(), true);
    assert.equal(await page.locator("#history li.empty").count(), 1);
    await page.waitForTimeout(600);
    assert.equal(
      await page.locator("#result-dialog").evaluate((e) => e.open),
      false,
    );

    await start(0.1);
    await move("e2", "e4");
    assert.equal(await page.locator("#clock-black-card.active").count(), 1);
    assert.equal(await page.locator("#clock-white-card.active").count(), 0);
    await page.waitForSelector("#result-dialog[open]", { timeout: 12000 });
    assert.match(
      await page.locator("#result-title").innerText(),
      /Trắng chiến thắng/,
    );
    assert.match(
      await page.locator("#result-reason").innerText(),
      /Đen đã hết thời gian/,
    );
    await page.screenshot({
      path: path.join(__dirname, "../build/chess-clock-result.png"),
      fullPage: true,
    });

    await page.click("#result-new");
    await ready();
    assert.equal(
      await page.locator("#result-dialog").evaluate((e) => e.open),
      false,
    );
    assert.equal(await page.locator("#clock-black").innerText(), "00:06");
    assert.equal(await page.locator("#history li.empty").count(), 1);
    await scenario("promotion");
    await page.click("#sq-a7");
    await page.click("#sq-a8");
    await page.waitForSelector("#promotion-dialog[open]");
    await page.waitForSelector("#result-dialog[open]", { timeout: 12000 });
    assert.equal(
      await page.locator("#promotion-dialog").evaluate((e) => e.open),
      false,
    );
    assert.match(
      await page.locator("#result-title").innerText(),
      /Đen chiến thắng/,
    );
    assert.equal(await page.locator("#history li.empty").count(), 1);

    await scenario("mate");
    await move("g6", "g7");
    await page.waitForSelector("#result-dialog[open]");
    assert.match(
      await page.locator("#result-title").innerText(),
      /Trắng chiến thắng/,
    );
    assert.match(await page.locator("#result-reason").innerText(), /chiếu hết/);
    await closeResult();
    await page.click("#undo");
    await ready();
    assert.equal(
      await page.locator("#result-dialog").evaluate((e) => e.open),
      false,
    );
    assert.match(
      await page.locator("#sq-g6").getAttribute("aria-label"),
      /Hậu Trắng/,
    );
    assert.equal(await page.locator("#clock-white-card.active").count(), 1);
    await move("g6", "g7");
    await page.waitForSelector("#result-dialog[open]");
    assert.match(
      await page.locator("#result-title").innerText(),
      /Trắng chiến thắng/,
    );

    await scenario("stalemate");
    await page.waitForSelector("#result-dialog[open]");
    assert.match(await page.locator("#result-title").innerText(), /Ván cờ hòa/);
    assert.equal(await page.locator(".clock-card.active").count(), 0);
    await scenario("initial");
    await page.fill("#time-minutes", "1.5");
    assert.equal(await page.locator("#clock-black").innerText(), "00:06");
    await page.click("#start-game");
    await ready();
    assert.equal(await page.locator("#clock-black").innerText(), "01:30");
    await page.fill("#time-minutes", "0");
    await page.click("#start-game");
    assert.equal(
      await page.locator("#time-minutes").evaluate((e) => e.validity.valid),
      false,
    );
    assert.equal(await page.locator("#clock-black").innerText(), "01:30");
    await start(20);
    await page.screenshot({
      path: path.join(__dirname, "../build/chess-clock-desktop.png"),
      fullPage: true,
    });
    await page.setViewportSize({ width: 390, height: 844 });
    assert.equal(
      await page.evaluate(function () {
        return document.documentElement.scrollWidth > innerWidth;
      }),
      false,
    );
    assert.equal(await page.locator(".clock-card").count(), 2);
    await page.screenshot({
      path: path.join(__dirname, "../build/chess-clock-mobile.png"),
      fullPage: true,
    });
    assert.deepEqual(errors, []);
    console.log(
      "PASS clock browser: 20m default, configurable duration, both timeout winners, promotion timeout, stopped clocks, mate/draw popup, undo, desktop/mobile.",
    );
    await context.close();
  } finally {
    await browser.close();
  }
})().catch(function (error) {
  console.error(error);
  process.exitCode = 1;
});
