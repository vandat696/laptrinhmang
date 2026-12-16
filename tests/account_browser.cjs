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
    await a.click("#players button");
    await b.click("#accept-invite");
    await a.click("#sq-e2");
    await a.click("#sq-e4");
    await b.waitForSelector("#move-submit:enabled");
    await b.click("#resign-game");
    await b.click("#confirm-resign");
    for (const p of [a, b]) {
      await p.click("#open-result");
      assert.match(await p.textContent("#match-log"), /1\. e2e4/);
      await p.click("#return-lobby");
    }
    await a.click("#logout");
    await a.click("#enter-lobby");
    await a.fill("#login-username", "Đạt");
    await a.fill("#login-password", "test-123");
    await a.click("#login-form button");
    await a.locator("#player-summary").filter({ hasText: "3 điểm" }).waitFor();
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
