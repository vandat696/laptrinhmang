/* Sample lobby for completing the frontend before the C lobby API is connected. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const players = [
    { id: 1, name: "MinhAnh", rank: 16, score: 48 },
    { id: 2, name: "QuangHuy", rank: 27, score: 27 },
    { id: 3, name: "LinhChi", rank: 31, score: 21 },
  ];
  let user,
    invitation = null,
    responseTimer = null,
    onMatch,
    visible = false;
  function message(text) {
    $("lobby-message").textContent = text;
    $("lobby-message").hidden = !text;
  }
  function clearInvite() {
    clearTimeout(responseTimer);
    responseTimer = null;
    invitation = null;
  }
  function renderInvite() {
    $("invitation-text").textContent = !invitation
      ? "Chưa có lời mời."
      : invitation.direction === "incoming"
        ? invitation.player.name + " mời bạn chơi."
        : "Đang chờ " + invitation.player.name + " trả lời.";
    $("incoming-actions").hidden =
      !invitation || invitation.direction !== "incoming";
    $("outgoing-actions").hidden =
      !invitation || invitation.direction !== "outgoing";
    $("invitation-time").hidden = !invitation;
    if (invitation)
      $("invitation-time").textContent =
        "Hết hạn sau " +
        Math.max(0, Math.ceil((invitation.expires - Date.now()) / 1000)) +
        " giây";
  }
  function duration() {
    const input = $("match-minutes");
    if (!input.checkValidity()) {
      input.reportValidity();
      return null;
    }
    return Math.round(Number(input.value) * 60000);
  }
  function enterMatch(player, time) {
    clearInvite();
    renderInvite();
    visible = false;
    onMatch({ ...player }, time);
  }
  function challenge(player) {
    const time = duration();
    if (!time || !user || Math.abs(player.rank - user.rank) > 10) return;
    clearInvite();
    message("");
    invitation = { player, direction: "outgoing", expires: Date.now() + 60000 };
    renderInvite();
    // Demo responses only. Replace with real invitation events from the server.
    responseTimer = setTimeout(function () {
      if (!invitation || invitation.player.id !== player.id || !visible) return;
      if (player.id === 2) {
        clearInvite();
        renderInvite();
        message(player.name + " đã từ chối lời mời.");
      } else enterMatch(player, time);
    }, 1800);
  }
  function render() {
    $("player-summary").textContent =
      "Hạng " + user.rank + " · " + user.score + " điểm";
    $("players").replaceChildren();
    players
      .filter((player) => player.name.toLowerCase() !== user.name.toLowerCase())
      .forEach(function (player) {
        const row = document.createElement("tr");
        [player.name, player.rank, player.score].forEach(function (value) {
          const cell = document.createElement("td");
          cell.textContent = value;
          row.appendChild(cell);
        });
        const cell = document.createElement("td"),
          button = document.createElement("button");
        const gap = Math.abs(player.rank - user.rank);
        button.className = "button";
        button.textContent = gap > 10 ? "Lệch " + gap + " bậc" : "Thách đấu";
        button.disabled = gap > 10;
        button.setAttribute(
          "aria-label",
          (gap > 10 ? "Không thể thách đấu " : "Thách đấu ") + player.name,
        );
        if (gap > 10) button.title = "Chênh lệch tối đa 10 bậc";
        button.addEventListener("click", () => challenge(player));
        cell.appendChild(button);
        row.appendChild(cell);
        $("players").appendChild(row);
      });
    renderInvite();
  }
  window.Lobby = {
    init: function (callback) {
      onMatch = callback;
      $("accept-invite").addEventListener("click", function () {
        if (!invitation || invitation.direction !== "incoming") return;
        if (Date.now() >= invitation.expires) {
          clearInvite();
          renderInvite();
          message("Lời mời đã hết hạn.");
          return;
        }
        const time = duration();
        if (time) enterMatch(invitation.player, time);
      });
      $("decline-invite").addEventListener("click", function () {
        clearInvite();
        renderInvite();
        message("Đã từ chối lời mời.");
      });
      $("cancel-invite").addEventListener("click", function () {
        clearInvite();
        renderInvite();
        message("Đã hủy lời mời.");
      });
      $("refresh-lobby").addEventListener("click", function () {
        clearInvite();
        message("");
        const player = players.find(
          (p) =>
            p.name.toLowerCase() !== user.name.toLowerCase() &&
            Math.abs(p.rank - user.rank) <= 10,
        );
        if (player)
          invitation = {
            player,
            direction: "incoming",
            expires: Date.now() + 60000,
          };
        render();
      });
      setInterval(function () {
        if (!visible || !invitation) return;
        if (Date.now() >= invitation.expires) {
          clearInvite();
          message("Lời mời đã hết hạn.");
        }
        renderInvite();
      }, 1000);
    },
    show: function (profile, welcome) {
      user = profile;
      visible = true;
      message("");
      if (welcome) $("refresh-lobby").click();
      else render();
    },
    hide: function () {
      visible = false;
      clearInvite();
      renderInvite();
    },
    updateScore: function (id, delta) {
      const player = players.find((p) => p.id === id);
      if (player) player.score += delta;
    },
  };
})();
