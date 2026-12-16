/* Start run_chess_lab.ps1 first. Uses the same Edge setup as chess_lab_browser.cjs. */
const assert = require("node:assert/strict");
const { chromium } = require(
  process.env.PLAYWRIGHT_MODULE ||
    "../build/browser-qa/node_modules/playwright-core",
);
const base = process.env.CHESS_APP_URL || "http://127.0.0.1:8020";
(async function () {
  const browser = await chromium.launch({ channel: "msedge", headless: true });
  const errors = [];
  try {
    const context = await browser.newContext({ locale: "vi-VN" });
    context.setDefaultTimeout(12000);
    async function tab(width) {
      const p = await context.newPage();
      p.on("pageerror", (e) => errors.push(e.message));
      await p.setViewportSize({ width, height: 900 });
      await p.goto(base + "/lobby");
      await p.waitForSelector("#lobby-screen");
      return p;
    }
    const a = await tab(1280),
      b = await tab(390);
    const white = await a.textContent("#nav-username");
    const black = await b.textContent("#nav-username");
    assert.notEqual(white, black);
    const challenge = (page, name) =>
      page
        .getByRole("button", { name: "Thách đấu " + name, exact: true })
        .click();
    const has = (page, selector, text) =>
      page.locator(selector).filter({ hasText: text }).waitFor();
    await challenge(a, black);
    await b.waitForSelector("#accept-invite");
    await a.click("#cancel-invite");
    await has(b, "#lobby-message", "đã hủy");
    await challenge(a, black);
    await b.click("#decline-invite");
    await has(a, "#lobby-message", "đã từ chối");
    // A dropped poll invalidates stale buttons. A later snapshot restores the list.
    const listRoute = "**/api/room/list*";
    await a.route(listRoute, (route) => route.abort());
    await has(a, "#lobby-message", "Mất kết nối");
    assert.equal(await a.locator("#players button").count(), 0);
    await a.unroute(listRoute);
    await a.fill("#match-minutes", "5");
    await challenge(a, black);
    await has(b, "#invitation-text", "5 phút");
    assert(
      await b.evaluate(
        () => document.documentElement.scrollWidth <= innerWidth,
      ),
    );
    const c = await tab(900);
    const third = await c.textContent("#nav-username");
    await challenge(c, black);
    await b.click("#next-invite");
    await has(b, "#invitation-text", third);
    await b.click("#next-invite");
    await has(b, "#invitation-text", white);
    await b.click("#accept-invite");
    await c.waitForSelector("#empty-lobby");
    await c.waitForSelector("#cancel-invite", { state: "hidden" });
    for (const p of [a, b]) {
      await p.waitForSelector("#sq-e2");
      assert.equal(await p.textContent("#white-name"), white);
      assert.equal(await p.textContent("#black-name"), black);
      assert.equal(await p.textContent("#clock-black"), "05:00");
    }
    assert(await b.isDisabled("#move-submit"));
    assert.equal(
      await b.locator("#board .square").first().getAttribute("id"),
      "sq-h1",
    );
    async function move(p, from, to) {
      await p.waitForSelector("#move-submit:enabled");
      await p.click("#sq-" + from);
      await p.click("#sq-" + to);
    }
    await move(a, "f2", "f3");
    await move(b, "e7", "e5");
    await move(a, "g2", "g4");
    await move(b, "d8", "h4");
    await has(a, "#end-title", "thua");
    await has(b, "#end-title", "thắng");
    assert.match(await a.textContent("#result-scores tr"), /42 → 39/);
    assert.match(await b.textContent("#result-scores tr"), /42 → 45/);
    const log = await a.textContent("#match-log");
    assert.match(log, /4\. d8h4\n/);
    assert.match(log, /RESULT 0-1\nREASON CHECKMATE/);
    assert.equal(await b.textContent("#match-log"), log);
    for (const p of [a, b]) {
      await p.click("#open-result");
      const [download] = await Promise.all([
        p.waitForEvent("download"),
        p.click("#download-log"),
      ]);
      const fs = require("node:fs");
      const path = require("node:path");
      const disk = path.join(
        __dirname,
        "..",
        "logs",
        download.suggestedFilename(),
      );
      assert.deepEqual(
        fs.readFileSync(await download.path()),
        fs.readFileSync(disk),
      );
      await p.click("#return-lobby");
    }
    await has(a, "#player-summary", "39 điểm");
    await has(b, "#player-summary", "45 điểm");
    await has(c, "#players", white);
    await has(c, "#players", black);
    await challenge(b, white);
    await a.click("#accept-invite");
    await a.waitForSelector("#sq-e2");
    await b.click("#member-nav [data-screen=lobby]");
    await b.waitForSelector("#leave-dialog[open]");
    await a.click("#resign-game");
    await a.click("#confirm-resign");
    await has(b, "#end-title", "thắng");
    await has(a, "#end-reason", "Bạn đã đầu hàng");
    await a.click("#open-result");
    await a.click("#return-lobby");
    assert.equal(await b.isVisible("#leave-dialog"), false);
    await b.click("#open-result");
    await b.click("#return-lobby");
    const stateRoute = "**/api/room/state*";
    const resignRoute = "**/api/room/resign*";
    await b.route(stateRoute, (route) => route.abort());
    await b.route(resignRoute, (route) => route.abort());
    await challenge(a, black);
    await b.click("#accept-invite");
    await b.waitForSelector("#retry-game");
    await b.click("#member-nav [data-screen=lobby]");
    await b.click("#leave-game");
    await has(b, "#board-message", "chưa xác nhận");
    assert(await b.isVisible("#game-screen"));
    await b.unroute(resignRoute);
    await b.click("#member-nav [data-screen=lobby]");
    await b.click("#leave-game");
    await b.waitForSelector("#lobby-screen");
    await has(a, "#end-title", "thắng");
    await has(a, "#end-reason", "đã đầu hàng");
    await b.unroute(stateRoute);
    await a.click("#open-result");
    await a.click("#return-lobby");
    await challenge(a, black);
    await b.click("#accept-invite");
    await a.waitForSelector("#game-screen");
    for (let i = 0; i < 2; i++) {
      await move(a, "g1", "f3");
      await move(b, "g8", "f6");
      await move(a, "f3", "g1");
      await move(b, "f6", "g8");
    }
    await a.click("#claim-draw");
    await has(a, "#end-reason", "lặp thế ba lần");
    await has(b, "#end-title", "hòa");
    await a.click("#open-result");
    await a.click("#return-lobby");
    // Invalidate the session on C while the board still polls, without waiting 120s.
    await b.click("#open-result");
    await b.click("#return-lobby");
    await challenge(a, black);
    await b.click("#accept-invite");
    await b.waitForSelector("#game-screen #sq-e2");
    await b.evaluate(() => RoomAPI.leave());
    await has(b, "#home-title", "hết hạn");
    assert.equal(await b.evaluate(() => Board.isActive()), false);
    await b.click("#enter-lobby");
    await b.waitForSelector("#lobby-screen");
    assert.notEqual(await b.textContent("#nav-username"), black);
    await has(a, "#end-title", "thắng");
    await a.click("#open-result");
    await a.click("#return-lobby");
    await a.click("#logout");
    await a.waitForURL(base + "/");
    assert.deepEqual(errors, []);
    console.log(
      "PASS three tabs: session expiry, scores, recovery, competing invitations, cancel, decline, accept, clocks, both colors, mate, log downloads, rematch, disconnect, resign, draw claim",
    );
  } finally {
    await browser.close();
  }
})().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
