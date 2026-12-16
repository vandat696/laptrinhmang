(function () {
  "use strict";
  if (!window.AccountAPI) return;
  const $ = (id) => document.getElementById(id);
  let user, offset, generation = 0, timer, index, frames, moves, black;
  let unread = 0, navigate;
  const seen = new Set();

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

  function notify(text, target) {
    const list = $("notice-list");
    list.querySelector("p")?.remove();
    const button = element("button", text);
    button.append(element("small", new Date().toLocaleTimeString("vi-VN", {
      hour: "2-digit", minute: "2-digit",
    }) + " · " + (target === "history" ? "Lịch sử đấu" : "Sảnh")));
    button.onclick = () => {
      closeBell();
      if (!Board.isActive()) navigate(target);
    };
    list.prepend(button);
    if (list.children.length > 30) list.lastChild.remove();
    if ($("notifications").hidden) {
      $("unread").textContent = ++unread;
      $("unread").hidden = false;
      $("bell").setAttribute("aria-label", "Thông báo, " + unread + " chưa đọc");
    }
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
      const file = i % 8, rank = Math.floor(i / 8);
      const name = "abcdefgh"[file] + (rank + 1);
      const piece = frames[index][i];
      const cell = element("div", "", "square");
      if ((file + rank) % 2 === 0) cell.classList.add("dark");
      if (name === move.slice(0, 2) || name === move.slice(2, 4)) cell.classList.add("last");
      cell.title = name + (piece === "." ? "" : " · " + ChessPieces.label(piece));
      cell.innerHTML = ChessPieces.render(piece);
      board.append(cell);
    }
    $("step-label").textContent = moves.length
      ? (index ? "Nước " + index + "/" + moves.length + " · " + move : "Thế xuất phát")
      : "Ván kết thúc trước nước đi đầu tiên.";
    $("prev-step").disabled = $("first-step").disabled = !index;
    $("next-step").disabled = $("last-step").disabled = index === moves.length;
    $("play-steps").disabled = !moves.length;
    if (index === moves.length) stop();
    const list = $("step-list");
    list.querySelector(".current")?.classList.remove("current");
    const active = list.children[index - 1];
    if (active) {
      active.classList.add("current");
      list.scrollTop = active.offsetTop - list.clientHeight / 2;
    } else list.scrollTop = 0;
  }

  function describe(game) {
    const side = game.white === user.name ? 1 : -1;
    const opponent = side === 1 ? game.black : game.white;
    const outcome = side * game.winner;
    const label = ["Thua −3", "Hòa 0", "Thắng +3"][outcome + 1];
    const date = new Date(game.start).toLocaleString("vi-VN", {
      dateStyle: "short", timeStyle: "short",
    });
    const info = [date, side === 1 ? "Cầm trắng" : "Cầm đen", game.count + " nước"].join(" · ");
    return { side, opponent, outcome, label, info,
      reason: Result.resultReason(game.reason, outcome, opponent) };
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
      frames = [data.initial];
      $("step-list").replaceChildren();
      const cells = data.initial.split("");
      for (const [move, ...changes] of data.steps) {
        for (let i = 0; i < changes.length; i += 2) cells[changes[i]] = changes[i + 1];
        frames.push(cells.join(""));
        const step = moves.push(move);
        const btn = element("button", step + ". " + move);
        btn.onclick = () => { stop(); draw(step); };
        $("step-list").append(btn);
      }
      $("history-status").textContent = "";
      $("history-list").hidden = $("history-pages").hidden = $("history-reload").hidden = true;
      $("replay").hidden = false;
      $("replay-title").textContent = game.white + " – " + game.black;
      $("replay-info").textContent = detail.info + " · " + detail.label + ". " + detail.reason;
      draw(0);
      window.scrollTo(0, 0);
    } catch {
      if (request === generation) $("history-status").textContent = "Không mở được ván này. Hãy thử lại.";
    }
  }

  async function load(start) {
    stop();
    const request = ++generation;
    offset = start;
    $("replay").hidden = $("history-pages").hidden = true;
    $("history-reload").hidden = $("history-list").hidden = false;
    $("history-list").replaceChildren();
    $("history-status").textContent = "Đang tải lịch sử…";
    try {
      const { total, games } = await RoomAPI.history({ offset });
      if (request !== generation) return;
      $("history-status").textContent = total
        ? (start + 1) + "–" + (start + games.length) + " / " + total + " ván · Mới nhất trước"
        : "Bạn chưa có ván đấu nào. Các ván đã kết thúc sẽ xuất hiện ở đây.";
      $("history-pages").hidden = total <= 20;
      $("older-back").disabled = !start;
      $("older-next").disabled = start + games.length >= total;
      for (const game of games) {
        const d = describe(game);
        const row = element("article", "", "history-row");
        const details = element("div", "");
        details.append(element("strong", d.opponent), element("p", d.info, "muted"), element("p", d.reason));
        const open = element("button", "Xem lại", "button");
        open.onclick = () => replay(game);
        row.append(details, element("span", d.label, ["loss", "draw", "win"][d.outcome + 1]), open);
        $("history-list").append(row);
      }
    } catch {
      if (request === generation) $("history-status").textContent = "Không tải được lịch sử. Hãy bấm Làm mới.";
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
      if ($("history-screen").hidden || $("replay").hidden || !$("notifications").hidden) return;
      if (e.key === "ArrowLeft") $("prev-step").click();
      if (e.key === "ArrowRight") $("next-step").click();
    });
    $("history-reload").onclick = () => load(0);
    $("close-replay").onclick = () => load(offset);
    $("older-back").onclick = () => load(offset - 20);
    $("older-next").onclick = () => load(offset + 20);
    $("first-step").onclick = () => { stop(); draw(0); };
    $("prev-step").onclick = () => { stop(); draw(index - 1); };
    $("next-step").onclick = () => { stop(); draw(index + 1); };
    $("last-step").onclick = () => { stop(); draw(moves.length); };
    $("play-steps").onclick = () => {
      if (timer) return stop();
      if (index === moves.length) draw(0);
      $("play-steps").textContent = "Tạm dừng";
      timer = setInterval(() => draw(index + 1), 900);
    };
  }

  window.MatchHistory = {
    init, notify,
    invite(item) {
      if (seen.has(item.id)) return;
      seen.add(item.id);
      notify(item.player.name + " mời bạn chơi · " + item.durationMs / 60000 + " phút", "lobby");
    },
    show(profile) { user = profile; load(0); },
    hide() { ++generation; stop(); },
  };
})();
