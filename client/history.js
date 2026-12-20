(function () {
  "use strict";
  if (!window.AccountAPI) return;
  const $ = (id) => document.getElementById(id);
  let user,
    offset,
    generation = 0,
    timer,
    index,
    frames,
    moves,
    black,
    notation;
  let unread = 0,
    navigate,
    retryTimer;
  const inviteButtons = new Map();

  function element(tag, text, style) {
    const node = document.createElement(tag);
    node.textContent = text;
    if (style) node.className = style;
    return node;
  }

  function closeBell() {
    $("notifications").hidden = true;
    $("bell").setAttribute("aria-expanded", "false");
  }

  function notify(text, target, inviteId) {
    const list = $("notice-list");
    list.querySelector("p")?.remove();
    const button = element("button", text);
    button.append(
      element(
        "small",
        new Date().toLocaleTimeString("vi-VN", {
          hour: "2-digit",
          minute: "2-digit",
        }) +
          " · " +
          (target === "history" ? "Lịch sử đấu" : "Sảnh"),
      ),
    );
    button.onclick = () => {
      closeBell();
      if (Board.isActive()) return;
      if (inviteId && !Lobby.selectInvite(inviteId)) return;
      navigate(target);
    };
    list.prepend(button);
    if (list.children.length > 30) list.lastChild.remove();
    if ($("notifications").hidden) {
      unread = Math.min(unread + 1, list.children.length);
      $("unread").textContent = unread;
      $("unread").hidden = false;
      $("bell").setAttribute(
        "aria-label",
        "Thông báo, " + unread + " chưa đọc",
      );
    }
    return button;
  }

  function stop() {
    clearInterval(timer);
    timer = null;
    $("play-steps").textContent = "Phát";
  }

  function draw(step) {
    index = step;
    const board = $("replay-board");
    const move = moves[index - 1] || "";
    board.replaceChildren();
    for (let n = 0; n < 64; n++) {
      const i = black ? n ^ 7 : n ^ 56;
      const file = i % 8,
        rank = Math.floor(i / 8);
      const name = "abcdefgh"[file] + (rank + 1);
      const piece = frames[index][i];
      const cell = element("div", "", "square");
      if ((file + rank) % 2 === 0) cell.classList.add("dark");
      if (name === move.slice(0, 2) || name === move.slice(2, 4))
        cell.classList.add("last");
      cell.title =
        name + (piece === "." ? "" : " · " + ChessPieces.label(piece));
      cell.innerHTML = ChessPieces.render(piece);
      board.append(cell);
    }
    $("step-label").textContent = moves.length
      ? index
        ? Math.ceil(index / 2) +
          (index % 2 ? ". " : "... ") +
          notation[index - 1]
        : "Thế xuất phát"
      : "Ván kết thúc trước nước đi đầu tiên.";
    $("prev-step").disabled = $("first-step").disabled = !index;
    $("next-step").disabled = $("last-step").disabled = index === moves.length;
    $("play-steps").disabled = !moves.length;
    if (index === moves.length) stop();
    const list = $("step-list");
    const moveTable = $("replay-moves");
    list.querySelector(".current")?.classList.remove("current");
    const active = index
      ? list.querySelector('[data-step="' + index + '"]')
      : null;
    if (active) {
      active.classList.add("current");
      moveTable.scrollTop =
        active.parentElement.offsetTop - moveTable.clientHeight / 2;
    } else moveTable.scrollTop = 0;
  }

  function describe(game) {
    const side = game.white === user.name ? 1 : -1;
    const opponent = side === 1 ? game.black : game.white;
    const outcome = side * game.winner;
    const label = ["Thua −3", "Hòa 0", "Thắng +3"][outcome + 1];
    const start = new Date(game.start);
    const date = start.toLocaleDateString("vi-VN", { dateStyle: "medium", timeZone: "Asia/Ho_Chi_Minh" });
    const time = start.toLocaleTimeString("vi-VN", { timeStyle: "short", timeZone: "Asia/Ho_Chi_Minh" });
    const color = side === 1 ? "Cầm trắng" : "Cầm đen";
    const count = game.count + " nước";
    const info = [date, time, color, count].join(" · ");
    return {
      side,
      opponent,
      outcome,
      label,
      info,
      date,
      time,
      color,
      count,
      reason: Result.resultReason(game.reason, outcome, opponent),
    };
  }

  function bindDownload(button, id) {
    button.textContent = "Tải log";
    button.disabled = false;
    button.onclick = async () => {
      const request = generation;
      button.disabled = true;
      button.textContent = "Đang tải…";
      try {
        const blob = await RoomAPI.fetchLog(id);
        if (generation !== request) return;
        Result.saveLog(blob, "match_" + id + ".log");
        button.textContent = "Tải log";
      } catch {
        if (generation === request) button.textContent = "Tải lại log";
      } finally {
        if (generation === request) button.disabled = false;
      }
    };
  }

  async function replay(game) {
    const request = ++generation;
    $("history-status").textContent = "Đang mở ván…";
    try {
      const data = await RoomAPI.history({ id: game.id });
      if (request !== generation) return;
      const detail = describe(game);
      black = detail.side === -1;
      moves = [];
      notation = data.san;
      frames = [data.initial];
      $("step-list").replaceChildren();
      const cells = data.initial.split("");
      for (const [move, ...changes] of data.steps) {
        for (let i = 0; i < changes.length; i += 2)
          cells[changes[i]] = changes[i + 1];
        frames.push(cells.join(""));
        const step = moves.push(move);
        if (step % 2) {
          const row = element("div", "", "move-row");
          row.append(element("span", Math.ceil(step / 2) + ".", "muted"));
          $("step-list").append(row);
        }
        const btn = element("button", notation[step - 1]);
        btn.dataset.step = step;
        btn.setAttribute(
          "aria-label",
          Math.ceil(step / 2) +
            (step % 2 ? ". Trắng " : ". Đen ") +
            btn.textContent,
        );
        btn.onclick = () => {
          stop();
          draw(step);
        };
        $("step-list").lastElementChild.append(btn);
      }
      $("history-status").textContent = "";
      $("history-list").hidden = $("history-pages").hidden = true;
      $("replay").hidden = false;
      bindDownload($("replay-log"), game.id);
      $("replay-white").textContent = game.white;
      $("replay-black").textContent = game.black;
      $("replay-outcome").className = ["loss", "draw", "win"][
        detail.outcome + 1
      ];
      $("replay-outcome").textContent = detail.label;
      $("replay-reason").textContent = detail.reason;
      $("replay-date").dateTime = new Date(game.start).toISOString();
      $("replay-date").textContent = detail.time + " · " + detail.date;
      $("replay-side").textContent = detail.color;
      $("replay-count").textContent = detail.count;
      draw(0);
      window.scrollTo(0, 0);
    } catch {
      if (request === generation)
        $("history-status").textContent = "Không mở được ván này. Hãy thử lại.";
    }
  }

  async function load(start) {
    stop();
    clearTimeout(retryTimer);
    const request = ++generation;
    offset = start;
    $("replay").hidden = $("history-pages").hidden = true;
    $("history-list").hidden = false;
    $("history-list").replaceChildren();
    $("history-status").textContent = "Đang tải lịch sử…";
    try {
      const { total, games } = await RoomAPI.history({ offset });
      if (request !== generation) return;
      $("history-status").textContent = total
        ? total +
          " ván" +
          (total > 20 ? " · Trang " + (Math.floor(start / 20) + 1) : "")
        : "Bạn chưa có ván đấu nào. Các ván đã kết thúc sẽ xuất hiện ở đây.";
      $("history-pages").hidden = total <= 20;
      $("older-back").disabled = !start;
      $("older-next").disabled = start + games.length >= total;
      for (const game of games) {
        const d = describe(game);
        const row = element("article", "", "history-row");
        const details = element("div", "");
        details.append(
          element("strong", d.opponent),
          element("p", d.info, "muted"),
          element("p", d.reason),
        );
        const open = element("button", "Xem lại", "button");
        open.onclick = () => replay(game);
        const download = element("button", "Tải log", "button history-log");
        bindDownload(download, game.id);
        row.append(
          details,
          element("span", d.label, ["loss", "draw", "win"][d.outcome + 1]),
          open,
          download,
        );
        $("history-list").append(row);
      }
    } catch {
      if (request === generation) {
        $("history-status").textContent = "Không tải được lịch sử. Đang thử lại…";
        retryTimer = setTimeout(() => load(start), 3000);
      }
    }
  }

  function init(go) {
    navigate = go;
    $("history-tab").hidden = $("bell").hidden = false;
    $("bell").onclick = () => {
      if (!$("notifications").hidden) return closeBell();
      $("notifications").hidden = false;
      $("bell").setAttribute("aria-expanded", "true");
      $("bell").setAttribute("aria-label", "Thông báo");
      unread = 0;
      $("unread").hidden = true;
    };
    document.addEventListener("click", (e) => {
      if (!e.target.closest("#bell, #notifications")) closeBell();
    });
    document.addEventListener("keydown", (e) => {
      if (e.key === "Escape") closeBell();
      if (
        $("history-screen").hidden ||
        $("replay").hidden ||
        !$("notifications").hidden
      )
        return;
      if (e.key === "ArrowLeft") $("prev-step").click();
      if (e.key === "ArrowRight") $("next-step").click();
    });
    $("close-replay").onclick = () => load(offset);
    $("older-back").onclick = () => load(offset - 20);
    $("older-next").onclick = () => load(offset + 20);
    $("first-step").onclick = () => {
      stop();
      draw(0);
    };
    $("prev-step").onclick = () => {
      stop();
      draw(index - 1);
    };
    $("next-step").onclick = () => {
      stop();
      draw(index + 1);
    };
    $("last-step").onclick = () => {
      stop();
      draw(moves.length);
    };
    $("play-steps").onclick = () => {
      if (timer) return stop();
      if (index === moves.length) draw(0);
      $("play-steps").textContent = "Tạm dừng";
      timer = setInterval(() => draw(index + 1), 900);
    };
  }

  window.MatchHistory = {
    init,
    notify,
    syncInvites(invites) {
      const current = new Set();
      for (const item of invites) {
        if (item.direction !== "incoming") continue;
        current.add(item.id);
        if (!inviteButtons.has(item.id)) {
          const text = item.player.name + " mời bạn chơi · " +
            item.durationMs / 60000 + " phút";
          inviteButtons.set(item.id, notify(text, "lobby", item.id));
        }
        inviteButtons.get(item.id).disabled = false;
      }
      for (const [id, button] of inviteButtons) {
        if (current.has(id)) continue;
        button.disabled = true;
        inviteButtons.delete(id);
      }
    },
    pauseInvites() {
      for (const button of inviteButtons.values()) button.disabled = true;
    },
    show(profile) {
      user = profile;
      load(0);
    },
    clear() {
      this.hide();
      user = frames = moves = notation = null;
      inviteButtons.clear();
      closeBell();
      unread = 0;
      $("unread").hidden = true;
      $("unread").textContent = "";
      $("bell").setAttribute("aria-label", "Thông báo");
      $("notice-list").replaceChildren(element("p", "Chưa có thông báo.", "muted"));
      $("replay").hidden = $("history-pages").hidden = true;
      $("replay-date").removeAttribute("datetime");
      for (const id of [
        "history-status", "history-list", "replay-board", "step-list", "step-label",
        "replay-white", "replay-black", "replay-outcome", "replay-reason",
        "replay-date", "replay-side", "replay-count",
      ]) $(id).replaceChildren();
    },
    hide() {
      ++generation;
      clearTimeout(retryTimer);
      stop();
    },
  };
})();
