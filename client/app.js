/* Điều hướng trang chủ, tài khoản, sảnh, ván đấu và kết quả. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const screens = [
    "home",
    "login",
    "register",
    "lobby",
    "history",
    "game",
    "result",
  ];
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
  function show(next, welcome = false) {
    if (!screens.includes(next)) return;
    if (["lobby", "history", "game", "result"].includes(next) && !user)
      next = "login";
    if (screen === "history") MatchHistory.hide();
    $("notifications").hidden = true;
    $("bell").setAttribute("aria-expanded", "false");
    if (next === "game" && !match) next = "lobby";
    if (next === "result" && (!match || !match.ended))
      next = match ? "game" : "lobby";
    screen = next;
    screens.forEach((name) => {
      $(name + "-screen").hidden = name !== next;
    });
    navbar();
    for (const link of document.querySelectorAll("#member-nav [data-screen]")) {
      if (link.dataset.screen === next)
        link.setAttribute("aria-current", "page");
      else link.removeAttribute("aria-current");
    }
    if (next === "lobby" || next === "history") {
      if (match) {
        Board.stop();
        match = null;
      }
      Lobby.show(user, welcome);
    }
    if (next === "history") MatchHistory.show(user);
    const title = $(next + "-title");
    if (title) title.focus({ preventScroll: true });
    window.scrollTo(0, 0);
  }
  function go(next) {
    if (Board.isActive() && next !== "game") {
      leaveAction = () => show(next);
      $("leave-dialog").showModal();
      return;
    }
    if (next !== "lobby" && next !== "history") Lobby.hide();
    show(next);
  }
  function clearSession() {
    leaveAction = null;
    Lobby.hide();
    Board.stop();
    Result.clear();
    window.MatchHistory?.clear();
    user = null;
    match = null;
    Auth.reset();
    document
      .querySelectorAll("dialog[open]")
      .forEach((dialog) => dialog.close());
    $("game-players").textContent = "";
    for (const id of ["white-name", "black-name"]) {
      $(id).textContent = "";
      $(id).title = "";
    }
    navbar();
  }

  let signingOut = false;
  async function logout(expired = false) {
    if (signingOut) return;
    signingOut = true;
    clearSession();
    const header = document.querySelector("header");
    $("main").inert = header.inert = true;
    const released = !window.RoomAPI || (await RoomAPI.leave());
    $("main").inert = header.inert = false;
    signingOut = false;

    if (window.RoomAPI && !window.AccountAPI) return location.replace("/");
    // Keep the form usable even if the server is unreachable during logout.
    if (expired || !released) {
      show("login");
      Auth.loginError(
        expired
          ? "Phiên đã hết hạn. Vui lòng đăng nhập lại."
          : "Máy chủ chưa xác nhận đăng xuất. Nếu tài khoản vẫn đang hoạt động, hãy thử lại sau 2 phút.",
      );
    } else show("home");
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
    const [white, black] =
      GameAPI.side === -1 ? [opponent, user] : [user, opponent];
    $("white-name").textContent = white.name;
    $("white-name").title = white.name + " · Trắng";
    $("black-name").textContent = black.name;
    $("black-name").title = black.name + " · Đen";
    show("game");
    await Board.start(duration);
  }
  function finalScores(match, data) {
    if (GameAPI.multiplayer) {
      const { white, black } = data.scores;
      if (GameAPI.side === -1) return { self: black, opponent: white };
      return { self: white, opponent: black };
    }
    // Practice has no accounts. C supplies the change for the local white player.
    const before = match.scoreBefore;
    const other = match.opponent.score;
    return {
      self: { before, after: before + data.whiteDelta },
      opponent: { before: other, after: other - data.whiteDelta },
    };
  }

  function sessionExpired() {
    if (window.AccountAPI) {
      void logout(true);
      return;
    }
    clearSession();
    show("home");
    $("guest-nav").hidden = true;
    $("home-title").textContent =
      "Phiên hoặc ván đã hết hạn. Vào lại sảnh để chơi tiếp.";
    $("enter-lobby").hidden = false;
    $("enter-lobby").textContent = "Vào lại sảnh";
  }

  function endMatch(data) {
    if (!match || match.ended) return;
    match.ended = true;
    const scores = finalScores(match, data);
    Result.render(match, data, user, scores);
    if (window.AccountAPI)
      MatchHistory.notify(
        $("end-title").textContent + " · " + match.opponent.name,
        "history",
      );
    user.score = scores.self.after;
    if (!GameAPI.multiplayer)
      Lobby.setScore(match.opponent.id, scores.opponent.after);
    // A remote finish supersedes an unanswered request to leave.
    if (leaveAction && !$("leave-game").disabled) {
      leaveAction = null;
      $("leave-dialog").close();
    }
    if (!leaveAction && !$("end-dialog").open) $("end-dialog").showModal();
  }
  Auth.init(function (profile) {
    user = profile;
    match = null;
    show("lobby", true);
  });
  Lobby.init(startMatch, sessionExpired);
  Board.init(endMatch, sessionExpired);
  document
    .querySelectorAll("[data-screen]")
    .forEach((button) =>
      button.addEventListener("click", () => go(button.dataset.screen)),
    );
  $("nav-home").addEventListener("click", function (event) {
    event.preventDefault();
    go(user ? "lobby" : "home");
  });
  $("enter-lobby").addEventListener("click", () => {
    if (window.RoomAPI && !window.AccountAPI) return location.reload();
    go(user ? "lobby" : "login");
  });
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
  $("return-lobby").addEventListener("click", () => go("lobby"));
  $("download-log").addEventListener("click", Result.download);
  show("home");
  if (window.AccountAPI) {
    MatchHistory.init(go);
    document.querySelector("#home-screen a").parentElement.hidden = true;
  } else if (window.RoomAPI) {
    $("guest-nav").hidden = true;
    $("enter-lobby").hidden = true;
    $("home-title").textContent = "Đang kết nối với sảnh…";
    $("lobby-title").textContent = "Sảnh hai người";
    document.querySelector("footer").textContent =
      "Thử trên máy này · Tên, hạng và điểm tạm thời";
    document.querySelector("footer").hidden = false;
    RoomAPI.join()
      .then((profile) => {
        user = profile;
        show("lobby");
      })
      .catch((error) => {
        $("home-title").textContent =
          error.status === 503
            ? "Sảnh đã đầy. Hãy thử lại sau."
            : "Không kết nối được sảnh. Tải lại trang để thử lại.";
      });
  }
})();
