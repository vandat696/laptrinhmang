/* Self-play UI; C validates moves, keeps both clocks and decides the result. */
(function () {
  "use strict";
  const $ = function (id) {
    return document.getElementById(id);
  };
  const state = {
    scenario: "initial",
    moves: [],
    data: null,
    selected: null,
    flipped: false,
    busy: false,
    gameId: null,
    durationMs: 1200000,
    clockMark: 0,
    revision: 0,
    resultShown: null,
    started: null,
  };
  let pendingPromotion = null,
    pollBusy = false;
  const statuses = [
    "Ván đang diễn ra",
    "Vua đang bị chiếu",
    "Trắng chiếu hết — Trắng thắng",
    "Đen chiếu hết — Đen thắng",
    "Hòa: hết nước đi, không bị chiếu",
    "Hòa: không đủ vật chất chiếu hết",
    "Hòa: giới hạn 75 nước",
  ];
  function squareName(i) {
    return "abcdefgh"[i % 8] + (Math.floor(i / 8) + 1);
  }
  function sideOf(piece) {
    return piece === "." ? 0 : piece === piece.toUpperCase() ? 1 : -1;
  }
  function sideName(side) {
    return side === 1 ? "Trắng" : "Đen";
  }
  function feedback(text, kind) {
    $("feedback").textContent = text;
    $("feedback").className = "feedback " + (kind || "");
    $("feedback").hidden = !text;
  }
  function description(data) {
    if (data.reason === "THREEFOLD") return "Hòa do lặp thế ba lần";
    if (data.reason === "FIVEFOLD") return "Hòa do lặp thế năm lần";
    if (data.reason === "FIFTY") return "Hòa theo yêu cầu sau 50 nước mỗi bên";
    if (data.reason === "RESIGNED")
      return (
        sideName(data.winner) +
        " thắng — " +
        sideName(-data.winner) +
        " đầu hàng"
      );
    return data.reason === "TIMEOUT"
      ? sideName(data.winner) +
          " thắng — " +
          sideName(-data.winner) +
          " hết giờ"
      : statuses[data.status] || "Trạng thái chưa xác định";
  }
  function updateResign() {
    const side = state.data ? state.data.turn : 1;
    $("claim-draw").hidden = !state.data?.claim;
    $("claim-draw").disabled = state.busy;
    $("resign").disabled = state.busy || !state.data || state.data.ended;
    $("resign").setAttribute("aria-label", "Đầu hàng cho " + sideName(side));
    $("resign").title =
      sideName(side) + " đầu hàng, " + sideName(-side) + " thắng";
  }
  function setBusy(value) {
    state.busy = value;
    updateResign();
    $("board").setAttribute("aria-busy", String(value));
    $("undo").disabled = value || !state.moves.length;
    ["reset", "scenario", "move-submit", "time-minutes", "start-game"].forEach(
      function (id) {
        $(id).disabled = value;
      },
    );
  }
  function clockText(ms) {
    const seconds = Math.max(0, Math.ceil(ms / 1000));
    return (
      String(Math.floor(seconds / 60)).padStart(2, "0") +
      ":" +
      String(seconds % 60).padStart(2, "0")
    );
  }
  function renderClocks() {
    const data = state.data;
    const elapsed =
      data && !data.ended
        ? Math.max(0, performance.now() - state.clockMark)
        : 0;
    [1, -1].forEach(function (side) {
      const name = side === 1 ? "white" : "black";
      const active = !!data && !data.ended && data.turn === side;
      const ms = data
        ? Math.max(
            0,
            (side === 1 ? data.whiteMs : data.blackMs) - (active ? elapsed : 0),
          )
        : state.durationMs;
      $("clock-" + name).textContent = clockText(ms);
      $("clock-" + name).dataset.remainingMs = String(Math.round(ms));
      $("clock-" + name + "-card").classList.toggle("active", active);
      $("clock-" + name + "-card").classList.toggle("low", ms < 60000);
      $("clock-" + name + "-card").setAttribute(
        "aria-label",
        sideName(side) + (active ? ", đến lượt" : ""),
      );
    });
  }
  function showResult() {
    const data = state.data;
    if (!data || !data.ended) return;
    const key =
      data.id + ":" + data.played + ":" + data.reason + ":" + data.winner;
    if (state.resultShown === key) return;
    state.resultShown = key;
    const log = Result.practiceLog(state.started, data, "Trắng", "Đen");
    $("result-log").onclick = $("board-log").onclick = () =>
      Result.saveLog(log, "match_" + data.id + ".log");
    pendingPromotion = null;
    if ($("promotion-dialog").open) $("promotion-dialog").close();
    $("result-title").textContent = data.winner
      ? sideName(data.winner) + " chiến thắng!"
      : "Ván cờ hòa";
    $("result-reason").textContent =
      data.reason === "TIMEOUT"
        ? sideName(-data.winner) + " đã hết thời gian."
        : data.reason === "RESIGNED"
          ? sideName(-data.winner) + " đã đầu hàng."
          : data.reason === "CHECKMATE"
            ? sideName(-data.winner) + " bị chiếu hết."
            : description(data) + ".";
    $("result-symbol").innerHTML = data.winner
      ? ChessPieces.render(data.winner === 1 ? "K" : "k")
      : "=";
    if (!$("result-dialog").open) $("result-dialog").showModal();
  }
  function renderBoard() {
    const data = state.data;
    $("board").replaceChildren();
    if (!data) return;
    const selectedName =
      state.selected === null ? "" : squareName(state.selected);
    const targets = new Set(
      data.legal
        .filter(function (m) {
          return m.slice(0, 2) === selectedName;
        })
        .map(function (m) {
          return m.slice(2, 4);
        }),
    );
    const last = state.moves[state.moves.length - 1] || "";
    for (let row = 0; row < 8; row++)
      for (let col = 0; col < 8; col++) {
        const rank = state.flipped ? row : 7 - row,
          file = state.flipped ? 7 - col : col,
          i = rank * 8 + file;
        const name = squareName(i),
          piece = data.board[i],
          cell = document.createElement("button");
        cell.type = "button";
        cell.dataset.square = name;
        cell.id = "sq-" + name;
        cell.className =
          "square" +
          ((rank + file) % 2 === 0 ? " dark" : "") +
          (i === state.selected ? " selected" : "") +
          (last.slice(0, 2) === name || last.slice(2, 4) === name
            ? " last"
            : "") +
          (data.checkSquare === i ? " in-check" : "") +
          (targets.has(name) && $("show-legal").checked ? " legal" : "") +
          (piece !== "." ? " has-piece" : "");
        cell.setAttribute(
          "aria-label",
          name + ": " + (piece === "." ? "ô trống" : ChessPieces.label(piece)),
        );
        cell.setAttribute("aria-pressed", String(state.selected === i));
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
        cell.addEventListener("click", function () {
          clickSquare(i);
        });
        cell.addEventListener("keydown", function (event) {
          const delta = {
            ArrowLeft: -1,
            ArrowRight: 1,
            ArrowUp: -8,
            ArrowDown: 8,
          }[event.key];
          if (delta) {
            event.preventDefault();
            const cells = Array.from($("board").children),
              next = cells.indexOf(cell) + delta;
            if (cells[next]) cells[next].focus();
          }
        });
        $("board").appendChild(cell);
      }
  }
  function render() {
    const data = state.data;
    if (!data) return;
    renderBoard();
    renderClocks();
    updateResign();
    $("turn-label").replaceChildren();
    const disc = document.createElement("span");
    disc.className = "turn-disc" + (data.turn === -1 ? " black" : "");
    disc.setAttribute("aria-hidden", "true");
    $("turn-label").append(
      disc,
      document.createTextNode(
        data.ended ? "Ván đã kết thúc" : "Lượt " + sideName(data.turn),
      ),
    );
    $("position-status").textContent = description(data);
    $("position-status").hidden = !data.ended && data.status === 0;
    $("history").replaceChildren();
    if (!state.moves.length) {
      const item = document.createElement("li");
      item.className = "empty";
      item.textContent = "Chưa có nước đi.";
      $("history").appendChild(item);
    } else
      state.moves.forEach(function (move, index) {
        const item = document.createElement("li"),
          side = data.startTurn * (index % 2 ? -1 : 1);
        const sideLabel = document.createElement("span");
        sideLabel.className = "move-side";
        sideLabel.textContent = index + 1 + ". " + sideName(side);
        const notation = document.createElement("span");
        notation.className = "move-notation";
        notation.textContent =
          move.slice(0, 2) +
          " → " +
          move.slice(2, 4) +
          (move[4] ? " = " + move[4].toUpperCase() : "");
        item.append(sideLabel, notation);
        $("history").appendChild(item);
      });
    $("history").scrollTop = $("history").scrollHeight;
    showResult();
  }
  function acceptData(data, clearSelection) {
    if (
      !data.board ||
      !Array.isArray(data.legal) ||
      !Array.isArray(data.moves) ||
      !Number.isFinite(data.whiteMs) ||
      !Number.isFinite(data.blackMs)
    )
      throw new Error("Dữ liệu không hợp lệ");
    if (state.data && state.data.ended && !data.ended) state.resultShown = null;
    state.gameId = data.id;
    state.data = data;
    $("board-log").hidden = !data.ended;
    state.moves = data.moves;
    state.clockMark = performance.now();
    if (clearSelection) state.selected = null;
  }
  async function request(action, values) {
    if (state.busy) return;
    setBusy(true);
    ++state.revision;
    try {
      const params = new URLSearchParams(values);
      const response = await fetch(
        "/api/game/" + action + "?" + params.toString(),
        { method: "POST", cache: "no-store" },
      );
      if (!response.ok) throw new Error("HTTP " + response.status);
      const data = await response.json();
      if (action === "start") {
        state.started = Date.now();
        state.scenario = values.scenario;
        state.durationMs = data.durationMs;
        state.resultShown = null;
        if ($("result-dialog").open) $("result-dialog").close();
      }
      acceptData(data, true);
      render();
      if (!data.valid && !data.ended)
        feedback("Nước đi không hợp lệ.", "error");
      else feedback("");
    } catch (error) {
      feedback("Không kết nối được máy chủ.", "connection");
      console.error(error);
    } finally {
      setBusy(false);
    }
  }
  async function pollGame() {
    if (
      pollBusy ||
      state.busy ||
      !state.gameId ||
      !state.data ||
      state.data.ended
    )
      return;
    pollBusy = true;
    const id = state.gameId,
      revision = state.revision;
    try {
      const response = await fetch("/api/game?id=" + id, { cache: "no-store" });
      if (!response.ok) throw new Error("HTTP " + response.status);
      const data = await response.json();
      if (id !== state.gameId || revision !== state.revision || state.busy)
        return;
      const justEnded = data.ended && !state.data.ended;
      acceptData(data, justEnded);
      if ($("feedback").classList.contains("connection")) feedback("");
      if (justEnded) {
        render();
        feedback("");
      } else renderClocks();
    } catch (error) {
      if (id === state.gameId && revision === state.revision)
        feedback("Mất kết nối với máy chủ.", "connection");
    } finally {
      pollBusy = false;
    }
  }
  function startGame(duration, scenario) {
    return request("start", {
      scenario: scenario || state.scenario,
      durationMs: duration,
      replace: state.gameId || 0,
    });
  }
  function startFromSettings() {
    if (!$("time-minutes").checkValidity()) {
      $("time-minutes").reportValidity();
      return;
    }
    const minutes = Number($("time-minutes").value);
    if (!Number.isFinite(minutes) || minutes < 0.1 || minutes > 180) {
      feedback("Chọn từ 0,1 đến 180 phút cho mỗi bên.", "error");
      return;
    }
    return startGame(Math.round(minutes * 60000), $("scenario").value);
  }
  function makeMove(move) {
    if (!state.data || state.busy) return;
    if (state.data.ended) return;
    return request("move", { id: state.gameId, move: move });
  }
  function clickSquare(i) {
    if (state.busy || !state.data) return;
    if (state.data.ended) return;
    const piece = state.data.board[i];
    if (sideOf(piece) === state.data.turn) {
      state.selected = state.selected === i ? null : i;
      renderBoard();
      feedback("");
      const focus = $("sq-" + squareName(i));
      if (focus) focus.focus();
      return;
    }
    if (state.selected === null) return;
    const move = squareName(state.selected) + squareName(i);
    const options = state.data.legal.filter(function (m) {
      return m.slice(0, 4) === move && m.length === 5;
    });
    if (options.length) {
      choosePromotion(move, options);
      return;
    }
    makeMove(move);
  }
  function choosePromotion(move, options) {
    pendingPromotion = move;
    $("promotion-options").replaceChildren();
    const names = { q: "Hậu", r: "Xe", b: "Tượng", n: "Mã" };
    options.forEach(function (m) {
      const type = m[4],
        button = document.createElement("button");
      button.type = "button";
      button.className = "promotion-option";
      button.setAttribute("aria-label", "Phong " + names[type]);
      button.innerHTML = ChessPieces.render(
        state.data.turn === 1 ? type.toUpperCase() : type,
      );
      const label = document.createElement("span");
      label.textContent = names[type];
      button.appendChild(label);
      button.addEventListener("click", function () {
        if (!pendingPromotion) return;
        const chosen = pendingPromotion + type;
        pendingPromotion = null;
        $("promotion-dialog").close();
        makeMove(chosen);
      });
      $("promotion-options").appendChild(button);
    });
    $("promotion-dialog").showModal();
  }
  $("move-form").addEventListener("submit", function (event) {
    event.preventDefault();
    const move = $("move-input").value.trim().toLowerCase();
    if (!/^[a-h][1-8][a-h][1-8][qrbn]?$/.test(move)) {
      feedback("Nhập đúng dạng e2e4, hoặc a7a8q khi phong cấp.", "error");
      return;
    }
    if (!state.data || state.busy) return;
    if (state.data.ended) return;
    if (move.length === 4) {
      const options = state.data.legal.filter(function (m) {
        return m.slice(0, 4) === move && m.length === 5;
      });
      if (options.length) {
        choosePromotion(move, options);
        return;
      }
    }
    makeMove(move);
    $("move-input").value = "";
  });
  $("game-settings").addEventListener("submit", function (event) {
    event.preventDefault();
    startFromSettings();
  });
  $("promotion-cancel").addEventListener("click", function () {
    pendingPromotion = null;
    $("promotion-dialog").close();
  });
  $("promotion-dialog").addEventListener("cancel", function () {
    pendingPromotion = null;
  });
  $("result-close").addEventListener("click", function () {
    $("result-dialog").close();
  });
  $("result-new").addEventListener("click", function () {
    $("result-dialog").close();
    startFromSettings();
  });
  $("undo").addEventListener("click", function () {
    request("undo", { id: state.gameId });
  });
  $("claim-draw").addEventListener("click", () =>
    request("claim", { id: state.gameId }),
  );
  $("resign").addEventListener("click", function () {
    if (state.busy || !state.data || state.data.ended) return;
    request("resign", { id: state.gameId });
  });
  $("reset").addEventListener("click", function () {
    startGame(state.durationMs);
  });
  $("scenario").addEventListener("change", function () {
    startGame(state.durationMs, $("scenario").value);
  });
  $("flip").addEventListener("click", function () {
    state.flipped = !state.flipped;
    renderBoard();
  });
  $("show-legal").addEventListener("change", renderBoard);
  document.addEventListener("visibilitychange", function () {
    if (!document.hidden) pollGame();
  });
  renderClocks();
  setInterval(function () {
    renderClocks();
    if (state.data && !state.data.ended) {
      const elapsed = performance.now() - state.clockMark;
      const ms =
        (state.data.turn === 1 ? state.data.whiteMs : state.data.blackMs) -
        elapsed;
      if (ms <= 0) pollGame();
    }
  }, 100);
  setInterval(pollGame, 500);
  startGame(1200000, "initial");
})();
