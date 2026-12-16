/* Frontend flow checks on Edge. Start the C lab first; Node 22+ is required. */
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const os = require("node:os");
const { spawn } = require("node:child_process");
const base = process.env.CHESS_APP_URL || "http://127.0.0.1:8020";
const profile = fs.mkdtempSync(path.join(os.tmpdir(), "chess-ui-qa-"));
const screenshots = path.resolve(__dirname, "../build/ui-qa");
const downloads = path.join(profile, "downloads");
const edgePath =
  process.env.EDGE_PATH ||
  "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe";
const pause = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
let browser, ws, closeBrowser;
(async function () {
  fs.mkdirSync(screenshots, { recursive: true });
  fs.mkdirSync(downloads);
  browser = spawn(
    edgePath,
    [
      "--headless=new",
      "--disable-gpu",
      "--no-first-run",
      "--no-default-browser-check",
      "--remote-debugging-port=0",
      "--user-data-dir=" + profile,
      "about:blank",
    ],
    { windowsHide: true, stdio: "ignore" },
  );
  let launchError;
  browser.on("error", (error) => {
    launchError = error;
  });
  for (
    let i = 0;
    !fs.existsSync(path.join(profile, "DevToolsActivePort"));
    i++
  ) {
    if (launchError) throw launchError;
    if (i > 100 || browser.exitCode !== null)
      throw new Error("Edge did not start");
    await pause(100);
  }
  const port = fs
    .readFileSync(path.join(profile, "DevToolsActivePort"), "utf8")
    .split(/\r?\n/)[0];
  const pages = await (
    await fetch("http://127.0.0.1:" + port + "/json/list")
  ).json();
  ws = new WebSocket(
    pages.find((page) => page.type === "page").webSocketDebuggerUrl,
  );
  await new Promise((resolve, reject) => {
    ws.onopen = resolve;
    ws.onerror = reject;
  });
  let sequence = 0;
  const pending = new Map(),
    errors = [];
  let loadFinished;
  ws.onmessage = (event) => {
    const message = JSON.parse(event.data);
    if (message.method === "Page.loadEventFired" && loadFinished) {
      loadFinished();
      loadFinished = null;
    }
    if (message.method === "Runtime.exceptionThrown")
      errors.push(message.params.exceptionDetails.text);
    if (!message.id) return;
    const task = pending.get(message.id);
    if (!task) return;
    pending.delete(message.id);
    clearTimeout(task.timeout);
    if (message.error) task.reject(new Error(JSON.stringify(message.error)));
    else task.resolve(message.result);
  };
  function send(method, params = {}) {
    return new Promise((resolve, reject) => {
      const id = ++sequence;
      const timeout = setTimeout(() => {
        pending.delete(id);
        reject(new Error(method + " timed out"));
      }, 15000);
      pending.set(id, { resolve, reject, timeout });
      ws.send(JSON.stringify({ id, method, params }));
    });
  }
  closeBrowser = () => send("Browser.close").catch(() => {});
  async function evaluate(expression) {
    const result = await send("Runtime.evaluate", {
      expression,
      awaitPromise: true,
      returnByValue: true,
    });
    if (result.exceptionDetails)
      throw new Error(JSON.stringify(result.exceptionDetails));
    return result.result.value;
  }
  async function until(expression) {
    const deadline = Date.now() + 18000;
    while (Date.now() < deadline) {
      if (await evaluate(expression)) return;
      await pause(100);
    }
    const detail = await evaluate(
      "JSON.stringify({url:location.pathname,ready:document.readyState,visible:[...document.querySelectorAll('main>section')].filter(s=>!s.hidden).map(s=>s.id),loginError:document.getElementById('login-error')?.textContent})",
    );
    throw new Error("Timed out: " + expression + " " + detail);
  }
  async function navigate(url) {
    const loaded = new Promise((resolve, reject) => {
      const timeout = setTimeout(
        () => reject(new Error("Page load timed out")),
        18000,
      );
      loadFinished = () => {
        clearTimeout(timeout);
        resolve();
      };
    });
    await send("Page.navigate", { url });
    await loaded;
  }
  const visible = (id) =>
    "!!document.getElementById(" +
    JSON.stringify(id) +
    ") && !document.getElementById(" +
    JSON.stringify(id) +
    ").hidden";
  const click = (id) =>
    evaluate("document.getElementById(" + JSON.stringify(id) + ").click()");
  const fill = (id, value) =>
    evaluate(
      "document.getElementById(" +
        JSON.stringify(id) +
        ").value=" +
        JSON.stringify(value),
    );
  const submit = (id) =>
    evaluate(
      "document.getElementById(" + JSON.stringify(id) + ").requestSubmit()",
    );
  const ready =
    "document.querySelectorAll('#board .square').length===64 && document.getElementById('board').getAttribute('aria-busy')==='false'";
  async function screenshot(file) {
    const result = await send("Page.captureScreenshot", {
      format: "png",
      captureBeyondViewport: true,
    });
    fs.writeFileSync(
      path.join(screenshots, file),
      Buffer.from(result.data, "base64"),
    );
  }
  async function bounds() {
    assert.equal(
      await evaluate(
        "document.documentElement.scrollWidth <= document.documentElement.clientWidth",
      ),
      true,
    );
  }
  await send("Page.enable");
  await send("Runtime.enable");
  await send("Browser.setDownloadBehavior", {
    behavior: "allow",
    downloadPath: downloads,
  });
  await send("Emulation.setDeviceMetricsOverride", {
    width: 1365,
    height: 1000,
    deviceScaleFactor: 1,
    mobile: false,
  });
  await navigate(base);
  await until(visible("home-screen"));
  assert.equal(
    await evaluate("document.getElementById('member-nav').hidden"),
    true,
  );
  assert.equal(
    await evaluate("document.querySelectorAll('#board .square').length"),
    0,
  );
  await screenshot("home.png");
  await evaluate(
    "document.querySelector('#guest-nav [data-screen=register]').click()",
  );
  await fill("register-username", "DemoUser");
  await fill("register-password", "abc123");
  await fill("register-confirm", "abcdef");
  await submit("register-form");
  await until(visible("register-error"));
  assert.equal(
    await evaluate("document.getElementById('register-screen').hidden"),
    false,
  );
  await fill("register-confirm", "abc123");
  await submit("register-form");
  await until(visible("lobby-screen"));
  assert.equal(
    await evaluate("document.getElementById('nav-username').textContent"),
    "DemoUser",
  );
  assert.equal(
    await evaluate("document.querySelectorAll('#players tr').length"),
    3,
  );
  assert.equal(
    await evaluate(
      "document.querySelector('#players tr:last-child button').disabled",
    ),
    true,
  );
  await screenshot("lobby.png");
  await click("decline-invite");
  assert.equal(
    await evaluate("document.getElementById('incoming-actions').hidden"),
    true,
  );
  await evaluate("document.querySelectorAll('#players button')[1].click()");
  await until(
    "document.getElementById('lobby-message').textContent.includes('đã từ chối')",
  );
  await evaluate("document.querySelector('#players button').click()");
  await click("cancel-invite");
  await pause(2100);
  assert.equal(
    await evaluate("document.getElementById('game-screen').hidden"),
    true,
  );
  await click("refresh-lobby");
  await click("accept-invite");
  await until(ready);
  await until(
    "[...document.querySelectorAll('#board img')].every(i=>i.complete&&i.naturalWidth===128)",
  );
  await screenshot("board.png");
  await fill("move-input", "e2e5");
  await submit("move-form");
  await until(
    "!document.getElementById('board-message').hidden && document.getElementById('board-message').textContent.includes('không hợp lệ')",
  );
  await click("sq-e2");
  assert.equal(
    await evaluate("document.querySelectorAll('.square.legal').length"),
    2,
  );
  await click("sq-e4");
  await until(
    "document.querySelectorAll('#move-history li').length===2 && !document.getElementById('resign-game').disabled",
  );
  await click("flip-board");
  assert.equal(
    await evaluate("document.querySelector('#board .square').dataset.square"),
    "h1",
  );
  await click("resign-game");
  await click("cancel-resign");
  assert.equal(
    await evaluate("document.getElementById('end-dialog').open"),
    false,
  );
  await click("resign-game");
  await click("confirm-resign");
  await until("document.getElementById('end-dialog').open");
  await click("open-result");
  await until(visible("result-screen"));
  assert.match(
    await evaluate("document.getElementById('result-scores').textContent"),
    /42 → 39/,
  );
  await screenshot("result.png");
  await click("download-log");
  let downloaded;
  for (let i = 0; i < 100; i++) {
    downloaded = fs
      .readdirSync(downloads)
      .find((file) => file.endsWith(".log"));
    if (downloaded) break;
    await pause(100);
  }
  assert.ok(downloaded, "Log download must finish");
  assert.match(
    fs.readFileSync(path.join(downloads, downloaded), "utf8"),
    /RESULT 0-1\nREASON RESIGNED/,
  );
  await click("review-board");
  assert.equal(
    await evaluate("document.getElementById('resign-game').disabled"),
    true,
  );
  await click("view-result");
  await click("return-lobby");
  assert.match(
    await evaluate("document.getElementById('player-summary').textContent"),
    /39 điểm/,
  );
  await evaluate("document.querySelector('#players button').click()");
  await until(ready + " && !document.getElementById('game-screen').hidden");
  await evaluate(
    "document.querySelector('#member-nav [data-screen=lobby]').click()",
  );
  await until("document.getElementById('leave-dialog').open");
  await click("stay-game");
  assert.equal(
    await evaluate("document.getElementById('game-screen').hidden"),
    false,
  );
  await evaluate(
    "document.querySelector('#member-nav [data-screen=lobby]').click()",
  );
  await click("leave-game");
  await until(visible("lobby-screen"));
  assert.match(
    await evaluate("document.getElementById('player-summary').textContent"),
    /36 điểm/,
  );
  await fill("match-minutes", "0.1");
  await click("refresh-lobby");
  await click("accept-invite");
  await until(
    "document.getElementById('end-dialog').open && document.getElementById('clock-white').textContent==='00:00'",
  );
  await click("open-result");
  assert.match(
    await evaluate("document.getElementById('result-reason').textContent"),
    /hết thời gian/,
  );
  await click("return-lobby");
  await click("logout");
  await until(visible("home-screen"));
  assert.equal(
    await evaluate("document.getElementById('guest-nav').hidden"),
    false,
  );
  for (const width of [390, 360]) {
    await send("Emulation.setDeviceMetricsOverride", {
      width,
      height: 844,
      deviceScaleFactor: 1,
      mobile: false,
    });
    await navigate(base);
    await until(visible("home-screen"));
    await bounds();
    await click("enter-lobby");
    await fill("login-username", "NguoiChoi_12345678901234");
    await fill("login-password", "abc123");
    await submit("login-form");
    await until(visible("lobby-screen"));
    await bounds();
    if (width === 390) await screenshot("lobby-mobile.png");
    await click("accept-invite");
    await until(ready);
    await bounds();
    if (width === 390) await screenshot("board-mobile.png");
    await click("logout");
    await until("document.getElementById('leave-dialog').open");
    await click("leave-game");
    await until(visible("home-screen"));
  }
  assert.deepEqual(errors, []);
  console.log(
    "PASS frontend: navbar, registration validation, login/logout, lobby/invitations, board/C moves, leave/resign, timeout, scores, log download, desktop/390px/360px",
  );
})()
  .catch((error) => {
    console.error(error);
    process.exitCode = 1;
  })
  .finally(async function () {
    if (closeBrowser && ws && ws.readyState === WebSocket.OPEN)
      await closeBrowser();
    if (ws) ws.close();
    if (browser && browser.exitCode === null) browser.kill();
    await pause(300);
    const root = path.resolve(os.tmpdir()) + path.sep;
    const target = path.resolve(profile);
    if (
      !target.startsWith(root) ||
      !path.basename(target).startsWith("chess-ui-qa-")
    )
      throw new Error("Unexpected QA profile path");
    if (fs.existsSync(target) && !fs.lstatSync(target).isSymbolicLink())
      fs.rmSync(target, {
        recursive: true,
        force: true,
        maxRetries: 15,
        retryDelay: 150,
      });
  });
