/* Both /play and /lobby use server snapshots. Practice uses sample players. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const rankLimit = 10;
  const matchDurationMs = 5 * 60 * 1000;
  let players = window.RoomAPI
    ? []
    : [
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
    const incoming = invitation?.direction === "incoming";
    $("incoming-actions").hidden = !incoming;
    $("outgoing-actions").hidden = invitation?.direction !== "outgoing";
    $("invitation-time").hidden = !invitation;
    if (!invitation) {
      $("invitation-text").textContent = "Chưa có lời mời.";
      return;
    }

    const { id, player, durationMs, expires } = invitation;
    const text = incoming
      ? player.name + " mời bạn chơi."
      : "Đang chờ " + player.name + " trả lời.";
    $("invitation-text").textContent = id
      ? "#" + id + " · " + text + " " + durationMs / 60000 + " phút mỗi bên."
      : text;
    const seconds = Math.max(0, Math.ceil((expires - Date.now()) / 1000));
    $("invitation-time").textContent = "Hết hạn sau " + seconds + " giây";
  }

  function enterMatch(player, time) {
    clearInvite();
    renderInvite();
    visible = false;
    onMatch({ ...player }, time);
  }
  function challenge(player, onChallenge) {
    if (
      !user ||
      player.name === user.name ||
      Math.abs(player.rank - user.rank) > rankLimit
    )
      return;
    if (onChallenge) return onChallenge(player.id, matchDurationMs);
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
      } else enterMatch(player, matchDurationMs);
    }, 1800);
  }
  function renderPlayers(onChallenge, standings) {
    $("player-summary").textContent =
      "Hạng " + user.rank + " · " + user.score + " điểm";
    $("players").replaceChildren();
    const ready = new Map(players.map((player) => [player.name, player]));
    ready.delete(user.name);
    const rows =
      standings || [user, ...ready.values()].sort((a, b) => a.rank - b.rank);
    for (const entry of rows) {
      const row = $("players").insertRow();
      const rank = row.insertCell();
      rank.textContent = entry.rank;
      if (entry.rank === 1) {
        const rankLabel = document.createElement("span");
        rankLabel.className = "rank-label";
        const number = document.createElement("span");
        number.textContent = entry.rank;
        const crown = document.createElement("img");
        crown.src = "/res/icons/top1.png";
        crown.alt = "";
        crown.className = "rank-crown";
        rankLabel.append(number, crown);
        rank.replaceChildren(rankLabel);
      }
      row.insertCell().textContent = entry.name;
      row.insertCell().textContent = entry.score;
      const cell = row.insertCell();
      const player = ready.get(entry.name);
      if (entry.name === user.name) {
        row.className = "self";
        row.setAttribute("aria-current", "true");
        cell.textContent = "Bạn";
      } else if (!player) {
        row.className = entry.online ? "busy" : "offline";
        cell.textContent = entry.online ? "Đang bận" : "Ngoại tuyến";
      } else {
        const button = document.createElement("button");
        const gap = Math.abs(player.rank - user.rank);
        button.className = "button";
        const blocked = gap > rankLimit;
        button.textContent = blocked ? "Lệch " + gap + " bậc" : "Thách đấu";
        button.disabled = blocked;
        button.setAttribute(
          "aria-label",
          (blocked ? "Không thể thách đấu " : "Thách đấu ") + player.name,
        );
        if (blocked) button.title = "Chênh lệch tối đa " + rankLimit + " bậc";
        button.addEventListener("click", () => challenge(player, onChallenge));
        cell.appendChild(button);
      }
    }
  }

  function liveLobby() {
    let invites = [],
      generation = 0,
      lastList = "",
      failed = false;
    let pending = 0,
      returning = false;
    const notices = {
      DECLINED: "Đối thủ đã từ chối lời mời.",
      CANCELLED: "Đối thủ đã hủy lời mời.",
      EXPIRED: "Lời mời đã hết hạn.",
      DUPLICATE: "Đã có lời mời giữa hai người.",
      INVALID: "Kiểm tra lại người chơi và thời lượng ván.",
      UNAVAILABLE: "Đối thủ không còn sẵn sàng.",
      RANK_GAP: "Chênh lệch tối đa " + rankLimit + " bậc.",
      FULL: "Sảnh đã đầy lời mời.",
      NOT_FOUND: "Lời mời không còn hiệu lực.",
      FORBIDDEN: "Bạn không thể thực hiện thao tác này.",
      CREATE_FAILED: "Chưa tạo được ván. Hãy thử lại.",
    };
    const next = $("next-invite");
    function display(item) {
      invitation = item || null;
      renderInvite();
      next.hidden = invites.length < 2;
      if (invitation) {
        next.textContent =
          "Lời mời tiếp theo (" +
          (invites.indexOf(item) + 1) +
          "/" +
          invites.length +
          ")";
      }
    }
    function clearList() {
      lastList = "";
      players = [];
      invites = [];
      display(null);
      $("players").replaceChildren();
      $("empty-lobby").hidden = true;
      $("player-summary").textContent = "";
    }

    function updatePlayers(data) {
      players = data.players.sort((a, b) => a.rank - b.rank);
      const list = JSON.stringify([data.self, players, data.standings]);
      if (list !== lastList) {
        lastList = list;
        renderPlayers(
          (id, durationMs) => sync("send", { id, durationMs }),
          data.standings,
        );
        $("empty-lobby").hidden = players.length > 0;
      }
    }

    function toInvitation(invite) {
      const incoming = invite.to === user.id;
      const peerId = incoming ? invite.from : invite.to;
      return {
        ...invite,
        direction: incoming ? "incoming" : "outgoing",
        player: players.find((player) => player.id === peerId),
        expires: Date.now() + invite.expiresInMs,
      };
    }

    function eventMessage(event) {
      const peer = players.find((player) => player.id === event.peer);
      const text = notices[event.code] || "Lời mời đã thay đổi.";
      return (
        "#" +
        event.id +
        " · " +
        text.replace("Đối thủ", peer?.name || "Đối thủ")
      );
    }

    function updateMessage(data, action, previous) {
      const updates = (data.events || []).map(eventMessage);
      if (window.AccountAPI) {
        for (const text of updates) MatchHistory.notify(text, "lobby");
        MatchHistory.syncInvites(invites);
      }
      if (data.error)
        message(notices[data.error] || "Không xử lý được yêu cầu.");
      else if (updates.length) message(updates.join(" "));
      else if (action === "cancel") message("Đã hủy lời mời.");
      else if (action === "decline") message("Đã từ chối lời mời.");
      else if (failed || action !== "list" || (!previous && invitation))
        message("");
      else if (previous && !invites.some((v) => v.id === previous))
        message("Lời mời không còn hiệu lực.");
    }

    function update(data, action) {
      Object.assign(user, data.self);
      if (data.match) {
        RoomAPI.enter(data.match);
        enterMatch(data.match.opponent, data.match.durationMs);
        return;
      }
      updatePlayers(data);
      const previous = invitation?.id;
      invites = data.invites
        .map(toInvitation)
        .filter((invite) => invite.player);
      display(invites.find((invite) => invite.id === previous) || invites[0]);
      updateMessage(data, action, previous);
      failed = false;
    }
    // Serialize refreshes and actions. An old poll cannot reopen a closed screen.
    let onExpired;
    let queue = Promise.resolve();
    function sync(action, values) {
      if (!visible || (pending && action === "list")) return;
      const version = generation;
      pending++;
      queue = queue.then(async () => {
        if (!visible || version !== generation) return;
        try {
          const data = await (returning
            ? RoomAPI.back()
            : RoomAPI.lobby(action, values));
          if (!visible || version !== generation) return;
          returning = false;
          update(data, action);
        } catch (error) {
          if (!visible || version !== generation) return;
          if (error.status === 404) return onExpired();
          failed = true;
          window.MatchHistory?.pauseInvites();
          clearList();
          message("Mất kết nối với sảnh. Đang thử lại…");
        } finally {
          if (version === generation) pending--;
        }
      });
    }
    return {
      init(callback, expired) {
        onExpired = expired;
        onMatch = callback;
        next.onclick = () =>
          display(invites[(invites.indexOf(invitation) + 1) % invites.length]);
        for (const action of ["accept", "decline", "cancel"]) {
          $(action + "-invite").onclick = () => {
            if (invitation) sync(action, { id: invitation.id });
          };
        }
        setInterval(() => sync("list"), 750);
      },
      // Resolve the notification against the latest snapshot, never its old index.
      selectInvite(id) {
        const item = invites.find((v) => v.id === id && v.direction === "incoming");
        if (!visible || !item || item.expires <= Date.now()) return false;
        display(item);
        return true;
      },
      show(profile) {
        if (visible) return;
        user = profile;
        visible = true;
        failed = false;
        clearList();
        $("player-summary").textContent = "Đang cập nhật…";
        message("");
        returning = true;
        sync("list");
      },
      hide() {
        visible = false;
        pending = 0;
        generation++;
        window.MatchHistory?.syncInvites([]);
        user = null;
        clearList();
        message("");
      },
    };
  }
  if (window.RoomAPI) {
    window.Lobby = liveLobby();
    return;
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
        enterMatch(invitation.player, matchDurationMs);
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
      $("demo-invite").hidden = false;
      $("demo-invite").addEventListener("click", function () {
        clearInvite();
        message("");
        const player = players.find(
          (p) =>
            p.name.toLowerCase() !== user.name.toLowerCase() &&
            Math.abs(p.rank - user.rank) <= rankLimit,
        );
        if (player)
          invitation = {
            player,
            direction: "incoming",
            expires: Date.now() + 60000,
          };
        renderPlayers();
        renderInvite();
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
      if (welcome) $("demo-invite").click();
      else {
        renderPlayers();
        renderInvite();
      }
    },
    hide: function () {
      visible = false;
      clearInvite();
      renderInvite();
    },
    setScore: function (id, score) {
      const player = players.find((p) => p.id === id);
      if (player) player.score = score;
    },
  };
})();
