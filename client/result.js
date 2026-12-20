/* Result presentation and C log download. Production scoring/log bytes come from C. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  let log = "",
    file = "";
  const reasons = {
    THREEFOLD: "Hòa do lặp thế ba lần.",
    FIVEFOLD: "Hòa do lặp thế năm lần.",
    FIFTY: "Hòa theo yêu cầu sau 50 nước mỗi bên.",
    CHECKMATE: "Chiếu hết.",
    STALEMATE: "Hết nước đi, không bị chiếu.",
    MATERIAL: "Không đủ vật chất chiếu hết.",
    SEVENTYFIVE: "Giới hạn 75 nước.",
  };

  function resultTitle(outcome) {
    if (outcome === 0) return "Ván cờ hòa";
    return outcome === 1 ? "Bạn thắng!" : "Bạn thua ván này";
  }

  function resultReason(reason, outcome, opponent) {
    const subject = outcome === -1 ? "Bạn" : opponent;
    if (reason === "RESIGNED") return subject + " đã đầu hàng.";
    if (reason === "TIMEOUT") return subject + " đã hết thời gian.";
    return reasons[reason] || "Ván đã kết thúc.";
  }

  function scoreRow(name, score, outcome) {
    const row = document.createElement("tr");
    const delta = score.after - score.before;
    const change = (delta > 0 ? "+" : "") + delta;
    const label = { 1: "Thắng", 0: "Hòa", "-1": "Thua" }[outcome];
    const points = score.before + " → " + score.after + " (" + change + ")";
    for (const text of [name, label, points]) {
      const cell = document.createElement("td");
      cell.textContent = text;
      row.appendChild(cell);
    }
    return row;
  }

  function vietnamTime(value) {
    return new Date(new Date(value).getTime() + 7 * 3600000)
      .toISOString().slice(0, 19).replace("T", " ");
  }

  function practiceLog(started, data, white, black) {
    const result = { 1: "1-0", "-1": "0-1", 0: "1/2-1/2" };
    const notation = data.san || data.moves;
    const rows = [];
    let i = 0;
    if (data.startTurn === -1 && notation.length) rows.push("1... " + notation[i++]);
    for (; i < notation.length; i += 2)
      rows.push(rows.length + 1 + ". " + notation.slice(i, i + 2).join(" "));
    return [
      "WHITE " + white + " 127.0.0.1",
      "BLACK " + black + " 127.0.0.1",
      "TIME_ZONE UTC+07:00",
      "START_TIME " + vietnamTime(started),
      "END_TIME   " + vietnamTime(Date.now()),
      "MOVES",
      ...rows,
      "RESULT " + result[data.winner],
      "REASON " + data.reason,
      "",
    ].join("\n");
  }

  async function receiveLog(data) {
    const status = $("log-status");
    const retry = $("retry-log");
    const name = file;
    retry.hidden = true;
    status.hidden = false;
    status.textContent = "Đang nhận bản ghi…";
    try {
      const blob = await RoomAPI.fetchLog(data.id, data.logSize);
      const text = await blob.text();
      if (name !== file) return;
      log = blob;
      $("match-log").textContent = text;
      $("download-log").disabled = false;
      status.hidden = true;
    } catch {
      if (name !== file) return;
      status.textContent = "Chưa nhận đủ bản ghi.";
      retry.hidden = false;
      retry.onclick = () => receiveLog(data);
    }
  }

  function renderLog(match, data, user) {
    file = "match_" + data.id + ".log";
    if (window.AccountAPI && data.logSaved) {
      log = "";
      $("download-log").disabled = true;
      $("match-log").textContent = "";
      document.querySelector("details.log").open = false;
      void receiveLog(data);
      return;
    }
    $("log-status").hidden = true;
    $("retry-log").hidden = true;
    if (!GameAPI.multiplayer) {
      log = practiceLog(match.started, data, user.name, match.opponent.name);
    } else if (
      typeof data.log !== "string" ||
      !data.log ||
      new TextEncoder().encode(data.log).length !== data.logSize
    ) {
      log = "";
      $("result-reason").textContent += " Chưa nhận đủ log từ máy chủ.";
    } else {
      log = data.log;
      if (!data.logSaved)
        $("result-reason").textContent +=
          " Máy chủ chưa lưu được log. Hãy tải bản sao.";
    }
    $("download-log").disabled = !log;
    $("match-log").textContent = log;
    document.querySelector("details.log").open = false;
  }

  function render(match, data, user, scores) {
    const outcome = data.winner * (GameAPI.side || 1);
    const opponent = match.opponent.name;
    const title = resultTitle(outcome);
    const reason = resultReason(data.reason, outcome, opponent);
    for (const prefix of ["result", "end"]) {
      $(prefix + "-title").textContent = title;
      $(prefix + "-reason").textContent = reason;
    }
    const { before, after } = scores.self;
    const delta = after - before;
    $("end-reason").textContent +=
      " Điểm của bạn: " + before + " → " + after + " (" + (delta > 0 ? "+" : "") + delta + ").";
    $("result-players").textContent = user.name + " — " + opponent;
    $("result-scores").replaceChildren(
      scoreRow(user.name, scores.self, outcome),
      scoreRow(opponent, scores.opponent, -outcome),
    );
    renderLog(match, data, user);
  }

  function saveLog(log, file) {
    if (!log) return;
    const url = URL.createObjectURL(
      log instanceof Blob ? log : new Blob([log], { type: "text/plain;charset=utf-8" }),
    );
    const link = document.createElement("a");
    link.href = url;
    link.download = file;
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  window.Result = {
    resultReason,
    render,
    clear() {
      log = file = "";
      $("download-log").disabled = true;
      $("match-log").replaceChildren();
      $("result-scores").replaceChildren();
      $("result-players").replaceChildren();
      for (const prefix of ["result", "end"]) {
        $(prefix + "-title").textContent = "";
        $(prefix + "-reason").textContent = "";
      }
    },
    download() {
      saveLog(log, file);
    },
    saveLog,
    practiceLog,
  };
})();
