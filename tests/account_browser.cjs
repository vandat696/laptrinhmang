/* Run via online_server.py against a fresh database, never a shared server. */
const fs = require("node:fs");
const path = require("node:path");
const assert = require("node:assert/strict");
const { chromium } = require(
  process.env.PLAYWRIGHT_MODULE ||
    "../build/browser-qa/node_modules/playwright-core",
);
const base = process.env.CHESS_APP_URL || "http://127.0.0.1:18087";
(async () => {
  const browser = await chromium.launch({ channel: "msedge", headless: true });
  try {
    const has = (page, selector, text) =>
      page.locator(selector).filter({ hasText: text }).waitFor();
    const challenge = (page, name) =>
      page.getByRole("button", { name: "Thách đấu " + name, exact: true }).click();
    const errors = [];
    async function submitAccount(page, action) {
      const [response] = await Promise.all([
        page.waitForResponse(
          (res) => new URL(res.url()).pathname === "/api/" + action,
        ),
        page.click("#" + action + "-form button"),
      ]);
      assert.equal(response.url(), new URL("/api/" + action, base).href);
      assert.equal(response.status(), 200, action);
      await page.waitForSelector("#lobby-screen");
    }

    async function signup(name, width) {
      const page = await browser.newPage({ viewport: { width, height: 900 } });
      page.setDefaultTimeout(15000);
      page.on("pageerror", (e) => errors.push(e.message));
      await page.goto(base);
      assert.equal(new URL(page.url()).pathname, "/play");
      await page.click("#guest-nav [data-screen=register]");
      await page.fill("#register-username", name);
      await page.fill("#register-password", "test-123");
      await page.fill("#register-confirm", "test-123");
      await submitAccount(page, "register");
      assert.equal(await page.textContent("#nav-username"), name);
      return page;
    }
    async function login(page, name, summary) {
      await page.fill("#login-username", name);
      await page.fill("#login-password", "test-123");
      await submitAccount(page, "login");
      await has(page, "#player-summary", summary);
    }
    async function checkSignedOut(page) {
      const fields = [
        "nav-username", "players", "player-summary", "match-log",
        "result-players", "result-scores", "move-history", "board",
        "white-name", "black-name", "result-title", "end-reason",
      ];
      for (const id of fields) {
        assert.equal(await page.textContent("#" + id), "", id);
      }
      assert(await page.isDisabled("#download-log"));
      assert.equal(await page.locator("#notice-list button, #history-list article").count(), 0);
      assert.equal(await page.locator("#replay-board .square, #step-list button").count(), 0);
      assert.equal(await page.textContent("#replay-white"), "");
      assert.equal(await page.textContent("#replay-black"), "");
      assert(await page.isHidden("#unread"));
    }

    const a = await signup("Đạt", 1280);
    const b = await signup("Minh", 390);
    const c = await signup("Duy", 900);
    await has(c, "#player-summary", "Hạng 3 · 0 điểm");
    await has(c, "#players", "Minh");
    assert.equal(await c.locator("#players tr").count(), 3);

    // Never act on a stale list after a failed poll.
    const list = "**/api/room/list*";
    await a.route(list, (route) => route.abort());
    await has(a, "#lobby-message", "Mất kết nối");
    assert.equal(await a.locator("#players tr").count(), 0);
    await a.unroute(list);
    await challenge(a, "Minh");
    await has(b, "#invitation-text", "5 phút");
    await b.click("#decline-invite");
    await has(a, "#lobby-message", "Minh đã từ chối");
    for (const page of [a, b]) {
      await page.waitForSelector("#players tr:nth-child(2)");
      assert.equal(await page.locator("#players .self").count(), 1);
      assert.equal(await page.locator("#players .self button").count(), 0);
      assert.equal(
        await page.textContent("#players .self td:nth-child(2)"),
        await page.textContent("#nav-username"),
      );
      assert.equal(
        await page.textContent("#players tr:first-child td:first-child"),
        "1",
      );
      await page.waitForSelector("#players tr:first-child .rank-crown");
    }
    await b.click("#history-tab");
    await b
      .locator("#history-status")
      .filter({ hasText: "chưa có ván" })
      .waitFor();
    await challenge(a, "Minh");
    // The second notification must select Duy even though Đạt was first.
    const notice = (name) =>
      b.locator("#notice-list button").filter({ hasText: name + " mời bạn" });
    await b.waitForSelector("#notice-list button:enabled", { state: "attached" });
    await challenge(c, "Minh");
    await b.waitForSelector("#unread");
    await b.click("#bell");
    await notice("Duy").click();
    await has(b, "#invitation-text", "Duy mời bạn");
    await b.click("#decline-invite");
    await has(c, "#lobby-message", "Minh đã từ chối");
    await b.click("#bell");
    assert(await notice("Duy").isDisabled());
    await b.locator("#notice-list button:enabled").filter({ hasText: "Đạt mời bạn" }).click();
    await has(b, "#invitation-text", "Đạt mời bạn");
    await b.click("#accept-invite");
    await c.waitForSelector("#empty-lobby");
    assert.equal(await c.locator("#players .busy").count(), 2);
    assert.equal(await c.locator("#players button").count(), 0);
    await b.waitForSelector("#sq-e2");
    assert.equal(await b.textContent("#clock-black"), "05:00");

    const state = "**/api/room/state*";
    await b.route(state, (route) => route.abort());
    await has(b, "#board-message", "Mất kết nối");
    await a.click("#sq-e2");
    await a.click("#sq-e4");
    await b.unroute(state);
    await b.waitForSelector("#move-submit:enabled");
    await b.click("#resign-game");
    await a.route("**/api/room/log?*", route => route.abort(), { times: 1 });
    await b.click("#confirm-resign");
    await has(a, "#end-reason", "0 → 3 (+3)");
    await has(b, "#end-reason", "0 → -3 (-3)");
    let firstLog;
    for (const p of [a, b]) {
      await p.click("#open-result");
      if (p === a) await p.click("#retry-log");
      await p.waitForSelector("#download-log:enabled");
      const [download] = await Promise.all([
        p.waitForEvent("download"),
        p.click("#download-log"),
      ]);
      const bytes = fs.readFileSync(await download.path());
      assert.match(download.suggestedFilename(), /^match_\d+\.log$/);
      assert.equal(bytes.toString(), await p.textContent("#match-log"));
      assert.match(bytes.toString(), /1\. e4\b/);
      if (firstLog) assert.deepEqual(bytes, firstLog);
      firstLog = bytes;
      if (process.env.CHESS_LOG_DIR) {
        const saved = path.join(process.env.CHESS_LOG_DIR, download.suggestedFilename());
        assert.deepEqual(bytes, fs.readFileSync(saved));
      }
      await p.click("#return-lobby");
    }
    await has(a, "#player-summary", "Hạng 1 · 3 điểm");
    await has(b, "#player-summary", "Hạng 3 · -3 điểm");
    await has(c, "#player-summary", "Hạng 2 · 0 điểm");
    await has(c, "#players", "Minh");

    // Hold the response to ensure the client waits for account release.
    let confirm;
    const allowed = new Promise((resolve) => {
      confirm = resolve;
    });
    const leave = "**/api/room/leave*";
    await a.route(leave, async (route) => {
      await allowed;
      await route.continue();
    }, { times: 1 });
    const leaving = a.waitForRequest(leave);
    await a.click("#logout");
    await leaving;
    assert.equal(await a.isVisible("#enter-lobby"), false);
    confirm();
    await a.click("#enter-lobby");
    await checkSignedOut(a);
    await login(a, "Đạt", "Hạng 1 · 3 điểm");

    for (const p of [a, b]) {
      await p.click("#history-tab");
      async function checkDownload(selector) {
        const [download] = await Promise.all([p.waitForEvent("download"), p.click(selector)]);
        assert.deepEqual(fs.readFileSync(await download.path()), firstLog);
      }
      await checkDownload(".history-log");
      await p.click(".history-row button:first-of-type");
      await checkDownload("#replay-log");
      await p.waitForSelector("#replay-board .square");
      assert.equal(await p.textContent("#step-list button"), "e4");
      assert.equal(
        await p
          .locator("#close-replay img")
          .evaluate((img) => img.naturalWidth > 0),
        true,
      );
      assert.equal(await p.locator("#replay-board .square").count(), 64);
      await p.click("#play-steps");
      await p.waitForSelector('#replay-board [title^="e4 "] img');
      await p.click("#prev-step");
      await p.waitForSelector('#replay-board [title^="e2 "] img');
      assert.equal(await p.textContent("#replay-white"), "Đạt");
      assert.equal(await p.textContent("#replay-black"), "Minh");
      await p.click("#close-replay");
    }

    // Invalidate one real session. Its next list response must require login.
    await b.evaluate(() => RoomAPI.leave());
    await has(b, "#login-error", "Phiên đã hết hạn");
    await checkSignedOut(b);
    await login(b, "Minh", "Hạng 3 · -3 điểm");

    // An offline client cannot even reload /play to display an error.
    await c.context().setOffline(true);
    await c.click("#logout");
    await has(c, "#login-error", "chưa xác nhận đăng xuất");
    await checkSignedOut(c);
    await c.context().setOffline(false);
    await a.click("#logout");
    await a.waitForSelector("#enter-lobby");
    await login(c, "Đạt", "Hạng 1 · 3 điểm");
    assert.equal(await c.textContent("#nav-username"), "Đạt");
    assert.deepEqual(errors, []);
    console.log(
      "PASS /play: 3 accounts, recovery, invites, scores, ranks, log downloads, concurrent notices, history, replay, offline logout, expiry and account switching",
    );
  } finally {
    await browser.close();
  }
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
