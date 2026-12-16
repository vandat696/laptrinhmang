/* Match UI backed by the C rule/clock harness. Black moves are simulated for this demo. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  let data = null,
    active = false,
    busy = false,
    polling = false,
    selected = null,
    flipped = false;
  let mark = 0,
    revision = 0,
    lastId = 0,
    endedId = null,
    opponentTimer = null,
    promotion = null,
    onEnd,
    onExpired;
  const mySide = () => GameAPI.side || 1;
  const name = (i) => "abcdefgh"[i % 8] + (Math.floor(i / 8) + 1);
  const sideOf = (p) => (p === "." ? 0 : p === p.toUpperCase() ? 1 : -1);
  function message(text, connection) {
    $("board-message").textContent = text;
    $("board-message").hidden = !text;
    $("board-message").dataset.connection = connection ? "true" : "false";
  }
  function clock(ms) {
    const seconds = Math.max(0, Math.ceil(ms / 1000));
    return (
      String(Math.floor(seconds / 60)).padStart(2, "0") +
      ":" +
      String(seconds % 60).padStart(2, "0")
    );
  }
  function controls() {
    const disabled = busy || !data || data.ended || data.turn !== mySide();
    $("claim-draw").hidden = !data?.claim || data.turn !== mySide();
    $("claim-draw").disabled = disabled;
    $("resign-game").disabled = GameAPI.multiplayer
      ? busy || !data || data.ended
      : disabled;
    $("move-submit").disabled = disabled;
    $("move-input").disabled = disabled;
    $("board").setAttribute("aria-busy", String(busy));
  }
  function clocks() {
    if (!data) return;
    const elapsed = data.ended ? 0 : Math.max(0, performance.now() - mark);
    [1, -1].forEach(function (side) {
      const key = side === 1 ? "white" : "black",
        running = !data.ended && data.turn === side;
      const ms = Math.max(
        0,
        (side === 1 ? data.whiteMs : data.blackMs) - (running ? elapsed : 0),
      );
      $("clock-" + key).textContent = clock(ms);
      $("clock-" + key + "-card").classList.toggle("active", running);
      $("clock-" + key + "-card").classList.toggle("low", ms < 60000);
    });
  }
  function board() {
    $("board").replaceChildren();
    if (!data) return;
    const from = selected === null ? "" : name(selected),
      last = data.moves.at(-1) || "";
    const targets = new Set(
      data.legal
        .filter((m) => m.slice(0, 2) === from)
        .map((m) => m.slice(2, 4)),
    );
    for (let row = 0; row < 8; row++)
      for (let col = 0; col < 8; col++) {
        const rank = flipped ? row : 7 - row,
          file = flipped ? 7 - col : col,
          i = rank * 8 + file;
        const square = name(i),
          piece = data.board[i],
          cell = document.createElement("button");
        cell.type = "button";
        cell.id = "sq-" + square;
        cell.dataset.square = square;
        cell.className =
          "square" +
          ((rank + file) % 2 === 0 ? " dark" : "") +
          (selected === i ? " selected" : "") +
          (last.slice(0, 2) === square || last.slice(2, 4) === square
            ? " last"
            : "") +
          (data.checkSquare === i ? " in-check" : "") +
          (piece !== "." ? " has-piece" : "") +
          (targets.has(square) && $("show-legal").checked ? " legal" : "");
        cell.setAttribute(
          "aria-label",
          square +
            ": " +
            (piece === "." ? "ô trống" : ChessPieces.label(piece)),
        );
        cell.setAttribute("aria-pressed", String(selected === i));
        if (piece !== ".") cell.innerHTML = ChessPieces.render(piece);
        if (col === 0) {
          const label = document.createElement("span");
          label.className = "coord rank";
          label.textContent = rank + 1;
          cell.appendChild(label);
        }
        if (row === 7) {
          const label = document.createElement("span");
          label.className = "coord file";
          label.textContent = "abcdefgh"[file];
          cell.appendChild(label);
        }
        cell.addEventListener("click", () => click(i));
        cell.addEventListener("keydown", function (event) {
          const delta = {
            ArrowLeft: -1,
            ArrowRight: 1,
            ArrowUp: -8,
            ArrowDown: 8,
          }[event.key];
          if (delta) {
            event.preventDefault();
            const next = row * 8 + col + delta;
            if (next >= 0 && next < 64) $("board").children[next].focus();
          }
        });
        $("board").appendChild(cell);
      }
  }
  function render() {
    if (!data) return;
    board();
    clocks();
    controls();
    $("turn-label").textContent = data.ended
      ? "Ván đã kết thúc"
      : data.status === 1
        ? (data.turn === 1 ? "Trắng" : "Đen") + " đang bị chiếu"
        : data.turn === mySide()
          ? "Lượt của bạn"
          : "Lượt đối thủ";
    $("move-history").replaceChildren();
    if (!data.moves.length) {
      const li = document.createElement("li");
      li.className = "muted";
      li.textContent = "Chưa có nước đi.";
      $("move-history").appendChild(li);
    }
    data.moves.forEach(function (move, i) {
      const li = document.createElement("li"),
        side = document.createElement("span"),
        notation = document.createElement("span");
      side.className = "muted";
      side.textContent = i + 1 + ". " + (i % 2 ? "Đen" : "Trắng");
      notation.textContent =
        move.slice(0, 2) +
        " → " +
        move.slice(2, 4) +
        (move[4] ? " = " + move[4].toUpperCase() : "");
      li.append(side, notation);
      $("move-history").appendChild(li);
    });
    $("move-history").scrollTop = $("move-history").scrollHeight;
  }
  function accept(next, full) {
    data = next;
    lastId = next.id;
    mark = performance.now();
    if (full || next.ended) render();
    else clocks();
    if (next.ended && endedId !== next.id) {
      endedId = next.id;
      clearTimeout(opponentTimer);
      opponentTimer = null;
      promotion = null;
      if ($("promotion-dialog").open) $("promotion-dialog").close();
      if ($("resign-dialog").open) $("resign-dialog").close();
      $("view-result").hidden = false;
      onEnd(next);
    }
  }
  function advance() {
    if (GameAPI.multiplayer) return;
    if (
      !active ||
      busy ||
      !data ||
      data.ended ||
      data.turn === 1 ||
      opponentTimer
    )
      return;
    opponentTimer = setTimeout(function () {
      opponentTimer = null;
      if (
        !active ||
        busy ||
        !data ||
        data.ended ||
        data.turn === 1 ||
        !data.legal.length
      )
        return;
      // A sample opponent, not a chess AI or a second connected player.
      const move = data.legal[Math.floor(Math.random() * data.legal.length)];
      void action("move", move);
    }, 550);
  }
  function handleFailure(error, version, text) {
    if (!active || version !== revision) return;
    if (GameAPI.multiplayer && error.status === 404) {
      onExpired();
      return;
    }
    message(text, true);
  }

  async function action(type, move) {
    if (!active || busy || !data || data.ended) return null;
    busy = true;
    selected = null;
    const version = ++revision;
    controls();
    try {
      const next = await GameAPI[type](data.id, move);
      if (!active || version !== revision) return null;
      accept(next, true);
      message(
        next.error === "HISTORY_LIMIT"
          ? "Ván thử đã đạt giới hạn ghi nước đi."
          : next.valid || next.ended
            ? ""
            : "Nước đi không hợp lệ.",
      );
      return next;
    } catch (error) {
      handleFailure(error, version, "Mất kết nối với máy chủ.");
      return null;
    } finally {
      if (version === revision) {
        busy = false;
        controls();
        advance();
      }
    }
  }
  async function poll() {
    if (!active || polling || busy || !data || data.ended) return;
    polling = true;
    const version = revision;
    try {
      const next = await GameAPI.state(data.id);
      if (!active || busy || version !== revision) return;
      const changed = next.played !== data.played || next.ended !== data.ended;
      accept(next, changed);
      if ($("board-message").dataset.connection === "true") message("");
      advance();
    } catch (error) {
      handleFailure(error, version, "Mất kết nối với máy chủ.");
    } finally {
      polling = false;
    }
  }
  function choosePromotion(move, options) {
    promotion = move;
    $("promotion-options").replaceChildren();
    const names = { q: "Hậu", r: "Xe", b: "Tượng", n: "Mã" };
    options.forEach(function (option) {
      const type = option[4],
        button = document.createElement("button");
      button.className = "promotion-option";
      button.setAttribute("aria-label", "Phong " + names[type]);
      button.innerHTML = ChessPieces.render(
        mySide() === 1 ? type.toUpperCase() : type,
      );
      const label = document.createElement("span");
      label.textContent = names[type];
      button.appendChild(label);
      button.addEventListener("click", function () {
        const chosen = promotion;
        promotion = null;
        $("promotion-dialog").close();
        if (chosen) void action("move", chosen + type);
      });
      $("promotion-options").appendChild(button);
    });
    $("promotion-dialog").showModal();
  }
  function move(text) {
    if (!active || busy || !data || data.ended || data.turn !== mySide())
      return;
    const options = data.legal.filter(
      (m) => m.length === 5 && m.slice(0, 4) === text,
    );
    if (options.length) choosePromotion(text, options);
    else void action("move", text);
  }
  function click(i) {
    if (!active || busy || !data || data.ended || data.turn !== mySide())
      return;
    if (sideOf(data.board[i]) === mySide()) {
      selected = selected === i ? null : i;
      message("");
      board();
      $("sq-" + name(i)).focus();
    } else if (selected !== null) move(name(selected) + name(i));
  }
  window.Board = {
    init: function (callback, expired) {
      onEnd = callback;
      onExpired = expired;
      $("claim-draw").addEventListener("click", () => action("claim"));
      $("flip-board").addEventListener("click", function () {
        flipped = !flipped;
        board();
      });
      $("show-legal").addEventListener("change", board);
      $("move-form").addEventListener("submit", function (event) {
        event.preventDefault();
        const text = $("move-input").value.trim().toLowerCase();
        if (!/^[a-h][1-8][a-h][1-8][qrbn]?$/.test(text)) {
          message("Nhập dạng e2e4 hoặc a7a8q.");
          return;
        }
        move(text);
        $("move-input").value = "";
      });
      $("cancel-promotion").addEventListener("click", function () {
        promotion = null;
        $("promotion-dialog").close();
      });
      $("promotion-dialog").addEventListener("cancel", function () {
        promotion = null;
      });
      document.addEventListener("visibilitychange", function () {
        if (!document.hidden) void poll();
      });
      setInterval(function () {
        if (active) clocks();
      }, 100);
      setInterval(poll, 500);
    },
    start: async function (duration) {
      active = true;
      busy = true;
      data = null;
      endedId = null;
      selected = null;
      flipped = mySide() === -1;
      clearTimeout(opponentTimer);
      opponentTimer = null;
      promotion = null;
      const version = ++revision;
      message("");
      $("board").replaceChildren();
      $("move-history").replaceChildren();
      $("turn-label").textContent = "Đang tải…";
      $("view-result").hidden = true;
      $("retry-game").hidden = true;
      $("clock-white").textContent = $("clock-black").textContent =
        clock(duration);
      controls();
      try {
        const next = await GameAPI.start(duration, lastId);
        if (!active || version !== revision) return;
        accept(next, true);
      } catch (error) {
        handleFailure(
          error,
          version,
          "Không kết nối được máy chủ. Hãy thử lại.",
        );
        if (active && version === revision) {
          $("turn-label").textContent = "Chưa bắt đầu";
          $("retry-game").hidden = false;
        }
      } finally {
        if (version === revision) {
          busy = false;
          controls();
          advance();
        }
      }
    },
    resign: async function () {
      // The lab resigns the side to move. Wait for the sample black reply first.
      for (let i = 0; i < 100; i++) {
        if (!active || data?.ended) return true;
        if (!busy && !data) {
          if (!GameAPI.multiplayer) return true;
          // The match ID comes from the lobby even if the first state request failed.
          const version = ++revision;
          busy = true;
          $("retry-game").disabled = true;
          try {
            const next = await GameAPI.resign();
            if (!active || version !== revision || !next.ended) return false;
            accept(next, true);
            return true;
          } catch (error) {
            handleFailure(
              error,
              version,
              "Máy chủ chưa xác nhận rời ván. Hãy thử lại.",
            );
            return false;
          } finally {
            if (version === revision) busy = false;
            $("retry-game").disabled = false;
          }
        }
        if (!busy && (GameAPI.multiplayer || data.turn === 1))
          return !!(await action("resign"))?.ended;
        await new Promise((resolve) => setTimeout(resolve, 50));
      }
      message("Chưa thể kết thúc ván. Hãy thử lại.", true);
      return false;
    },
    stop: function () {
      active = false;
      busy = false;
      revision++;
      clearTimeout(opponentTimer);
      opponentTimer = null;
      promotion = null;
    },
    isActive: function () {
      return active && (!data || !data.ended);
    },
  };
})();
