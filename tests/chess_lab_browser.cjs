/* Optional browser QA. Install playwright-core in build/browser-qa first.
 * Run with the C lab server already listening (default localhost:8020).
 */
const assert = require("node:assert/strict");
const path = require("node:path");
const { chromium } = require(
  process.env.PLAYWRIGHT_MODULE ||
    "../build/browser-qa/node_modules/playwright-core",
);
const base = process.env.CHESS_LAB_URL || "http://127.0.0.1:8020/lab";
const root = path.resolve(__dirname, "..");
(async function () {
  const browser = await chromium.launch({ channel: "msedge", headless: true });
  const errors = [];
  try {
    const context = await browser.newContext({
      viewport: { width: 1365, height: 1050 },
      locale: "vi-VN",
    });
    const page = await context.newPage();
    page.on("pageerror", function (e) {
      errors.push(e.message);
    });
    const ready = async function () {
      await page.waitForFunction(function () {
        return (
          document.querySelectorAll("#board .square").length === 64 &&
          document.getElementById("board").getAttribute("aria-busy") === "false"
        );
      });
    };
    const assertPngPieces = async function (target, selector) {
      await target.waitForFunction(
        function (selector) {
          const images = Array.from(document.querySelectorAll(selector));
          return (
            images.length === 32 &&
            images.every(function (image) {
              return (
                image.complete &&
                image.naturalWidth > 0 &&
                image.naturalHeight > 0
              );
            })
          );
        },
        selector,
        { timeout: 10000 },
      );
      assert.equal(await target.locator(selector).count(), 32);
    };
    const dismissResult = async function () {
      if (await page.locator("#result-dialog").evaluate((e) => e.open))
        await page.click("#result-close");
    };
    const scenario = async function (value) {
      await dismissResult();
      await page.selectOption("#scenario", value);
      await ready();
    };
    const clickMove = async function (from, to) {
      await page.click("#sq-" + from);
      await page.click("#sq-" + to);
      await ready();
    };
    const label = function (square) {
      return page.locator("#sq-" + square).getAttribute("aria-label");
    };
    await page.goto(base);
    await ready();
    assert.equal(await page.locator("#board .square").count(), 64);
    await assertPngPieces(page, "#board img.chess-piece");
    assert.equal(
      await page.evaluate(function () {
        return document.characterSet;
      }),
      "UTF-8",
    );
    assert.match(await page.locator("#turn-label").innerText(), /Lượt Trắng/);
    await page.screenshot({
      path: path.join(root, "build/chess-lab-desktop.png"),
      fullPage: true,
    });

    await page.click("#sq-e2");
    assert.equal(await page.locator(".square.legal").count(), 2);
    await page.click("#sq-e4");
    await ready();
    assert.match(await label("e4"), /Tốt Trắng/);
    assert.match(await page.locator("#turn-label").innerText(), /Lượt Đen/);
    await clickMove("e7", "e5");
    await clickMove("g1", "f3");
    assert.equal(await page.locator("#history li").count(), 3);
    await dismissResult();
    await page.click("#undo");
    await ready();
    assert.match(await label("g1"), /Mã Trắng/);
    assert.equal(await page.locator("#history li").count(), 2);

    await page.click("#reset");
    await ready();
    await page.fill("#move-input", "e2e5");
    await page.click("#move-submit");
    await ready();
    assert.match(await page.locator("#feedback").innerText(), /không hợp lệ/);
    assert.match(await label("e2"), /Tốt Trắng/);
    assert.equal(await page.locator("#history li.empty").count(), 1);

    await scenario("castle");
    await clickMove("e1", "g1");
    assert.match(await label("g1"), /Vua Trắng/);
    assert.match(await label("f1"), /Xe Trắng/);
    await clickMove("e8", "c8");
    assert.match(await label("c8"), /Vua Đen/);
    await scenario("enpassant");
    await clickMove("e5", "d6");
    assert.match(await label("d6"), /Tốt Trắng/);
    assert.match(await label("d5"), /ô trống/);
    await scenario("pin");
    await clickMove("e2", "f2");
    assert.match(await page.locator("#feedback").innerText(), /không hợp lệ/);
    assert.match(await label("e2"), /Xe Trắng/);
    await scenario("promotion");
    await page.click("#sq-a7");
    await page.click("#sq-a8");
    await page.waitForSelector("#promotion-dialog[open]");
    assert.equal(await page.locator(".promotion-option").count(), 4);
    await page.locator('[aria-label="Phong Mã"]').click();
    await ready();
    assert.match(await label("a8"), /Mã Trắng/);
    await dismissResult();
    await page.click("#undo");
    await ready();
    assert.match(await label("a7"), /Tốt Trắng/);
    await scenario("mate");
    await clickMove("g6", "g7");
    assert.match(
      await page.locator("#position-status").innerText(),
      /Trắng thắng/,
    );
    assert.match(
      await page.locator("#result-title").innerText(),
      /Trắng chiến thắng/,
    );
    await dismissResult();
    const endedBoard = await page.locator("#board").innerHTML();
    await page.click("#sq-h8");
    assert.equal(await page.locator("#board").innerHTML(), endedBoard);
    assert.equal(await page.locator("#feedback").isHidden(), true);
    await dismissResult();
    await page.click("#undo");
    await ready();
    assert.match(await label("g6"), /Hậu Trắng/);
    await scenario("stalemate");
    assert.match(await page.locator("#position-status").innerText(), /Hòa/);
    await scenario("seventyfive");
    await clickMove("a1", "a2");
    assert.match(await page.locator("#position-status").innerText(), /75 nước/);
    await scenario("initial");
    await page.click("#flip");
    assert.equal(
      await page.locator("#board .square").first().getAttribute("data-square"),
      "h1",
    );
    await page.click("#flip");
    assert.equal(
      await page.locator("#board .square").first().getAttribute("data-square"),
      "a8",
    );
    assert.equal(
      await page.evaluate(function () {
        return document.documentElement.scrollWidth > innerWidth;
      }),
      false,
    );

    await page.goto(new URL("/preview", base).href);
    await assertPngPieces(page, ".cp-piece img.chess-piece");
    assert.equal(
      await page.evaluate(function () {
        return document.characterSet;
      }),
      "UTF-8",
    );
    assert.equal(
      (await page.locator(".cp-brand").innerText()).trim(),
      "Cờ vua",
    );
    await page.screenshot({
      path: path.join(root, "build/chess-preview-fixed.png"),
      fullPage: true,
    });
    await context.close();

    const mobile = await browser.newContext({
      viewport: { width: 390, height: 844 },
      deviceScaleFactor: 1,
      isMobile: true,
      hasTouch: true,
      locale: "vi-VN",
    });
    const small = await mobile.newPage();
    small.on("pageerror", function (e) {
      errors.push(e.message);
    });
    await small.goto(base);
    await small.waitForSelector("#sq-e2");
    await small.waitForFunction(function () {
      return (
        document.getElementById("board").getAttribute("aria-busy") === "false"
      );
    });
    assert.equal(
      await small.evaluate(function () {
        return document.documentElement.scrollWidth > innerWidth;
      }),
      false,
    );
    await assertPngPieces(small, "#board img.chess-piece");
    await small.click("#sq-e2");
    await small.click("#sq-e4");
    await small.waitForFunction(function () {
      return document
        .getElementById("sq-e4")
        .getAttribute("aria-label")
        .includes("Tốt Trắng");
    });
    await small.screenshot({
      path: path.join(root, "build/chess-lab-mobile.png"),
      fullPage: true,
    });
    await mobile.close();
    assert.deepEqual(errors, []);
    console.log(
      "PASS browser: PNG/UTF-8, legal/illegal moves, undo/reset/flip, castling, en-passant, promotion dialog, mate/draw, desktop/mobile.",
    );
  } finally {
    await browser.close();
  }
})().catch(function (error) {
  console.error(error);
  process.exitCode = 1;
});
