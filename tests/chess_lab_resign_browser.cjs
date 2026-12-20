/* Browser checks for the self-play resignation button. */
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
      await page.click("#result-close");
    };
    await page.goto(base);
    await ready();
    assert.equal(await page.locator("#resign").isEnabled(), true);
    assert.equal(
      await page.locator("#resign").getAttribute("aria-label"),
      "Đầu hàng cho Trắng",
    );
    await page.click("#resign");
    await ready();
    await page.waitForSelector("#result-dialog[open]");
    assert.match(
      await page.locator("#result-title").innerText(),
      /Đen chiến thắng/,
    );
    assert.match(
      await page.locator("#result-reason").innerText(),
      /Trắng đã đầu hàng/,
    );
    assert.equal(await page.locator(".clock-card.active").count(), 0);
    const white = await page
      .locator("#clock-white")
      .getAttribute("data-remaining-ms");
    const black = await page
      .locator("#clock-black")
      .getAttribute("data-remaining-ms");
    await page.waitForTimeout(250);
    assert.equal(
      await page.locator("#clock-white").getAttribute("data-remaining-ms"),
      white,
    );
    assert.equal(
      await page.locator("#clock-black").getAttribute("data-remaining-ms"),
      black,
    );
    async function downloadLog(selector) {
      const [download] = await Promise.all([page.waitForEvent("download"), page.click(selector)]);
      return require("node:fs").readFileSync(await download.path(), "utf8");
    }
    const log = await downloadLog("#result-log");
    assert.match(log, /TIME_ZONE UTC\+07:00\nSTART_TIME .+\nEND_TIME .+\nMOVES\nRESULT 0-1\nREASON RESIGNED/);
    assert.doesNotMatch(log, /^(MATCH|START|END) /m);
    await closeResult();
    assert.equal(await downloadLog("#board-log"), log);
    assert.equal(await page.locator("#resign").isDisabled(), true);
    const endedBoard = await page.locator("#board").innerHTML();
    await page.click("#sq-e2");
    assert.equal(await page.locator("#board").innerHTML(), endedBoard);
    assert.equal(await page.locator("#feedback").isHidden(), true);
    await page.click("#start-game");
    await ready();
    await page.click("#sq-e2");
    assert.equal(await page.isVisible("#board-log"), false);
    await page.click("#sq-e4");
    await ready();
    assert.equal(
      await page.locator("#resign").getAttribute("aria-label"),
      "Đầu hàng cho Đen",
    );
    await page.click("#resign");
    await ready();
    await page.waitForSelector("#result-dialog[open]");
    assert.match(
      await page.locator("#result-title").innerText(),
      /Trắng chiến thắng/,
    );
    assert.match(await downloadLog("#result-log"), /1\. e4\nRESULT 1-0/);
    assert.match(
      await page.locator("#result-reason").innerText(),
      /Đen đã đầu hàng/,
    );
    await page.screenshot({
      path: path.join(__dirname, "../build/chess-resign-result.png"),
      fullPage: true,
    });
    await closeResult();
    await page.click("#undo");
    await ready();
    assert.equal(await page.locator("#resign").isEnabled(), true);
    assert.equal(
      await page.locator("#resign").getAttribute("aria-label"),
      "Đầu hàng cho Trắng",
    );
    await page.click("#resign");
    await ready();
    await page.waitForSelector("#result-dialog[open]");
    assert.match(
      await page.locator("#result-title").innerText(),
      /Đen chiến thắng/,
    );
    await closeResult();
    await page.selectOption("#scenario", "stalemate");
    await ready();
    await closeResult();
    assert.equal(await page.locator("#resign").isDisabled(), true);

    await page.setViewportSize({ width: 390, height: 844 });
    await page.goto(base);
    await ready();
    assert.equal(
      await page.evaluate(function () {
        return document.documentElement.scrollWidth > innerWidth;
      }),
      false,
    );
    await page.locator("#resign").scrollIntoViewIfNeeded();
    await page.screenshot({
      path: path.join(__dirname, "../build/chess-resign-mobile.png"),
      fullPage: true,
    });
    await page.click("#resign");
    await ready();
    await page.waitForSelector("#result-dialog[open]");
    assert.match(
      await page.locator("#result-title").innerText(),
      /Đen chiến thắng/,
    );
    assert.deepEqual(errors, []);
    console.log(
      "PASS resignation browser: either side, winner popup, frozen clocks, disabled after end, undo/new game, desktop/mobile.",
    );
    await context.close();
  } finally {
    await browser.close();
  }
})().catch(function (error) {
  console.error(error);
  process.exitCode = 1;
});
