/* Run against a disposable online server, as this creates two accounts. */
const assert = require("node:assert/strict");
const { chromium } = require(
  process.env.PLAYWRIGHT_MODULE ||
    "../build/browser-qa/node_modules/playwright-core",
);
const base = process.env.CHESS_APP_URL || "http://127.0.0.1:18087";
(async () => {
  const browser = await chromium.launch({ channel: "msedge", headless: true });
  try {
    const context = await browser.newContext();
    context.setDefaultTimeout(10000);
    const errors = [];
    async function signup(name) {
      const page = await context.newPage();
      page.on("pageerror", (e) => errors.push(e.message));
      await page.goto(base);
      await page.click("#guest-nav [data-screen=register]");
      await page.fill("#register-username", name);
      await page.fill("#register-password", "test-123");
      await page.fill("#register-confirm", "test-123");
      await page.click("#register-form button");
      await page.waitForSelector("#lobby-screen");
      assert.equal(await page.textContent("#nav-username"), name);
      return page;
    }
    const a = await signup("Đạt");
    const b = await signup("Minh");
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
    await a.click("#players button");
    await b.waitForSelector("#unread");
    await b.click("#bell");
    await b.click("#notice-list button");
    await b.click("#accept-invite");
    await a.click("#sq-e2");
    await a.click("#sq-e4");
    await b.waitForSelector("#move-submit:enabled");
    await b.click("#resign-game");
    await a.route("**/api/room/log?*", route => route.abort(), { times: 1 });
    await b.click("#confirm-resign");
    let firstLog;
    for (const p of [a, b]) {
      await p.click("#open-result");
      if (p === a) await p.click("#retry-log");
      await p.waitForSelector("#download-log:enabled");
      const [download] = await Promise.all([
        p.waitForEvent("download"),
        p.click("#download-log"),
      ]);
      const bytes = require("node:fs").readFileSync(await download.path());
      assert.match(download.suggestedFilename(), /^match_\d+\.log$/);
      assert.equal(bytes.toString(), await p.textContent("#match-log"));
      if (firstLog) assert.deepEqual(bytes, firstLog);
      firstLog = bytes;
      assert.match(await p.textContent("#match-log"), /1\. e2e4/);
      await p.click("#return-lobby");
    }
    await Promise.all([a.waitForEvent("load"), a.click("#logout")]);
    await a.click("#enter-lobby");
    await a.fill("#login-username", "Đạt");
    await a.fill("#login-password", "test-123");
    await a.click("#login-form button");
    await a.locator("#player-summary").filter({ hasText: "3 điểm" }).waitFor();
    for (const p of [a, b]) {
      await p.click("#history-tab");
      await p.click(".history-row button");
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
      await p.click("#close-replay");
    }
    assert.deepEqual(errors, []);
    console.log(
      "PASS Edge signup, two tabs, move, resign, log, logout, login and score",
    );
  } finally {
    await browser.close();
  }
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
