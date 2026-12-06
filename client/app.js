/* Screen flow for the frontend demo. No real account or multiplayer session yet. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const screens = ["home", "login", "register", "lobby", "game", "result"];
  let user = null,
    match = null,
    screen = "home",
    leaveAction = null;
  function navbar() {
    $("guest-nav").hidden = !!user;
    $("member-nav").hidden = !user;
    $("nav-username").textContent = user ? user.name : "";
    $("nav-username").title = user ? user.name : "";
  }
  function show(next) {
    if (!screens.includes(next)) return;
    if (["lobby", "game", "result"].includes(next) && !user) next = "login";
    if (next === "game" && !match) next = "lobby";
    if (next === "result" && (!match || !match.ended))
      next = match ? "game" : "lobby";
    screen = next;
    screens.forEach((name) => {
      $(name + "-screen").hidden = name !== next;
    });
    navbar();
    if (next === "lobby") Lobby.show(user, false);
    const title = $(next + "-title");
    if (title) title.focus({ preventScroll: true });
    window.scrollTo(0, 0);
  }
  function go(next) {
    if (Board.isActive() && next !== "game") {
      leaveAction = () => {
        Board.stop();
        match = null;
        show(next);
      };
      $("leave-dialog").showModal();
      return;
    }
    if (screen === "lobby" && next !== "lobby") Lobby.hide();
    show(next);
  }
  function logout() {
    Lobby.hide();
    Board.stop();
    user = null;
    match = null;
    Auth.reset();
    document
      .querySelectorAll("dialog[open]")
      .forEach((dialog) => dialog.close());
    show("home");
  }
  async function startMatch(opponent, duration) {
    Lobby.hide();
    match = {
      opponent,
      duration,
      started: new Date().toISOString(),
      scoreBefore: user.score,
      ended: false,
    };
    $("game-title").textContent = "Ván cờ";
    $("game-players").textContent = user.name + " — " + opponent.name;
    $("white-name").textContent = user.name;
    $("white-name").title = user.name + " · Trắng";
    $("black-name").textContent = opponent.name;
    $("black-name").title = opponent.name + " · Đen";
    show("game");
    await Board.start(duration);
  }
  function endMatch(data) {
    if (!match || match.ended) return;
    match.ended = true;
    const delta = Result.render(match, data, user);
    user.score += delta;
    Lobby.updateScore(match.opponent.id, -delta);
    if (!leaveAction) $("end-dialog").showModal();
  }
  Auth.init(function (profile) {
    user = profile;
    match = null;
    show("lobby");
    Lobby.show(user, true);
  });
  Lobby.init(startMatch);
  Board.init(endMatch);
  document
    .querySelectorAll("[data-screen]")
    .forEach((button) =>
      button.addEventListener("click", () => go(button.dataset.screen)),
    );
  $("nav-home").addEventListener("click", function (event) {
    event.preventDefault();
    go(user ? "lobby" : "home");
  });
  $("enter-lobby").addEventListener("click", () =>
    go(user ? "lobby" : "login"),
  );
  $("logout").addEventListener("click", function () {
    if (Board.isActive()) {
      leaveAction = logout;
      $("leave-dialog").showModal();
    } else logout();
  });
  $("stay-game").addEventListener("click", function () {
    leaveAction = null;
    $("leave-dialog").close();
  });
  $("leave-dialog").addEventListener("cancel", function () {
    leaveAction = null;
  });
  $("leave-game").addEventListener("click", async function () {
    $("leave-game").disabled = true;
    $("stay-game").disabled = true;
    const success = await Board.resign();
    $("leave-game").disabled = false;
    $("stay-game").disabled = false;
    $("leave-dialog").close();
    const action = leaveAction;
    leaveAction = null;
    if (success && action) action();
  });
  $("resign-game").addEventListener("click", () =>
    $("resign-dialog").showModal(),
  );
  $("cancel-resign").addEventListener("click", () =>
    $("resign-dialog").close(),
  );
  $("confirm-resign").addEventListener("click", async function () {
    $("resign-dialog").close();
    await Board.resign();
  });
  $("retry-game").addEventListener("click", function () {
    if (match) void Board.start(match.duration);
  });
  $("open-result").addEventListener("click", function () {
    $("end-dialog").close();
    show("result");
  });
  $("close-end").addEventListener("click", () => $("end-dialog").close());
  $("view-result").addEventListener("click", () => show("result"));
  $("review-board").addEventListener("click", () => show("game"));
  $("return-lobby").addEventListener("click", function () {
    Board.stop();
    match = null;
    show("lobby");
  });
  $("download-log").addEventListener("click", Result.download);
  show("home");
})();
