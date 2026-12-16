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
  window.Result = {
    render: function (match, data, user) {
      const outcome = data.winner * (GameAPI.side || 1);
      const delta = outcome === 0 ? 0 : outcome === 1 ? 3 : -3;
      const title =
        outcome === 0
          ? "Ván cờ hòa"
          : outcome === 1
            ? "Bạn thắng!"
            : "Bạn thua ván này";
      const reason =
        data.reason === "RESIGNED"
          ? outcome === -1
            ? "Bạn đã đầu hàng."
            : match.opponent.name + " đã đầu hàng."
          : data.reason === "TIMEOUT"
            ? outcome === -1
              ? "Bạn đã hết thời gian."
              : match.opponent.name + " đã hết thời gian."
            : reasons[data.reason] || "Ván đã kết thúc.";
      $("result-title").textContent = title;
      $("result-reason").textContent = reason;
      $("end-title").textContent = title;
      $("end-reason").textContent = reason;
      $("result-players").textContent = user.name + " — " + match.opponent.name;
      $("result-scores").replaceChildren();
      [
        [user.name, delta, match.scoreBefore],
        [match.opponent.name, -delta, match.opponent.score],
      ].forEach(function (player) {
        const row = document.createElement("tr");
        [
          player[0],
          player[1] > 0 ? "Thắng" : player[1] < 0 ? "Thua" : "Hòa",
          player[2] +
            " → " +
            (player[2] + player[1]) +
            " (" +
            (player[1] > 0 ? "+" : "") +
            player[1] +
            ")",
        ].forEach(function (text) {
          const cell = document.createElement("td");
          cell.textContent = text;
          row.appendChild(cell);
        });
        $("result-scores").appendChild(row);
      });
      file = "match_" + data.id + ".log";
      log =
        typeof data.log === "string"
          ? data.log
          : [
              "MATCH " + data.id,
              "START " + match.started,
              "END " + new Date().toISOString(),
              "WHITE " + user.name + " 127.0.0.1",
              "BLACK " + match.opponent.name + " 127.0.0.1",
              "MOVES",
              ...data.moves.map((move, i) => i + 1 + ". " + move),
              "RESULT " +
                (data.winner === 1
                  ? "1-0"
                  : data.winner === -1
                    ? "0-1"
                    : "1/2-1/2"),
              "REASON " + data.reason,
            ].join("\n");
      if (GameAPI.multiplayer) {
        if (
          !data.log ||
          new TextEncoder().encode(data.log).length !== data.logSize
        ) {
          log = "";
          $("result-reason").textContent += " Chưa nhận đủ log từ máy chủ.";
        } else if (!data.logSaved) {
          $("result-reason").textContent +=
            " Máy chủ chưa lưu được log. Hãy tải bản sao.";
        }
      }
      $("download-log").disabled = !log;
      $("match-log").textContent = log;
      document.querySelector("details.log").open = false;
      return delta;
    },
    download: function () {
      if (!log) return;
      const url = URL.createObjectURL(
        new Blob([log], { type: "text/plain;charset=utf-8" }),
      );
      const link = document.createElement("a");
      link.href = url;
      link.download = file;
      document.body.appendChild(link);
      link.click();
      link.remove();
      setTimeout(() => URL.revokeObjectURL(url), 1000);
    },
  };
})();
