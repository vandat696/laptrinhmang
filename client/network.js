/* HTTP adapter for the existing C lab. Account/lobby server APIs are not implemented. */
(function () {
  "use strict";
  async function request(action, values) {
    const path = "/api/game" + (action ? "/" + action : "");
    const response = await fetch(path + "?" + new URLSearchParams(values), {
      method: action ? "POST" : "GET",
      cache: "no-store",
    });
    if (!response.ok) throw new Error("HTTP " + response.status);
    const data = await response.json();
    if (
      typeof data.id !== "number" ||
      typeof data.board !== "string" ||
      data.board.length !== 64 ||
      !Array.isArray(data.legal) ||
      !Array.isArray(data.moves) ||
      !Number.isFinite(data.whiteMs) ||
      !Number.isFinite(data.blackMs)
    ) {
      throw new Error("Invalid game response");
    }
    return data;
  }
  window.GameAPI = {
    start: function (duration, replace) {
      return request("start", {
        scenario: "initial",
        durationMs: duration,
        replace: replace || 0,
      });
    },
    state: function (id) {
      return request("", { id: id });
    },
    move: function (id, move) {
      return request("move", { id: id, move: move });
    },
    resign: function (id) {
      return request("resign", { id: id });
    },
  };
})();
