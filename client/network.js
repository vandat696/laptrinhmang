/* Local C HTTP adapters for timed games and two-tab lobby tests. */
(function () {
  "use strict";
  async function request(action, values) {
    const path = "/api/game" + (action ? "/" + action : "");
    const response = await fetch(path + "?" + new URLSearchParams(values), {
      method: action ? "POST" : "GET",
      cache: "no-store",
    });
    if (!response.ok) throw new Error("HTTP " + response.status);
    return validateGame(await response.json());
  }
  function validateGame(data) {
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
    claim: (id) => request("claim", { id }),
    resign: function (id) {
      return request("resign", { id: id });
    },
  };
  // Separate loopback test sessions for /lobby. One key per tab, never in a URL.
  if (location.pathname !== "/lobby") return;
  const key = crypto.randomUUID().replaceAll("-", "");
  let match = null, joined = false;

  async function room(action, values = {}) {
    const response = await fetch("/api/room/" + action + "?" + new URLSearchParams(values), {
      method: "POST",
      headers: { "X-Lab-Key": key },
      cache: "no-store",
      keepalive: action === "leave",
      signal: AbortSignal.timeout(5000),
    });
    if (!response.ok) throw new Error("HTTP " + response.status);
    return response.json();
  }
  async function lobby(action, values) {
    const data = await room(action, values);
    if (!Number.isInteger(data.self?.id) || !Array.isArray(data.players) ||
        !Array.isArray(data.invites) || (data.match &&
        (!/^\d+$/.test(data.match.id) || ![1, -1].includes(data.match.side)))) {
      throw new Error("Invalid lobby response");
    }
    return data;
  }
  async function play(action, id, move) {
    const data = await room(action, move ? { id, move } : { id });
    if (String(data.id) !== String(id)) throw new Error("Unexpected game ID");
    return validateGame(data);
  }
  function leave() {
    if (!joined) return;
    joined = false;
    void room("leave").catch(() => {}); // Server also expires inactive tabs.
  }
  // A player reading a result still owns the session. Avoid fetching the log again.
  setInterval(() => {
    if (joined && match && document.getElementById("view-result").hidden === false)
      void room("ping").catch(() => {});
  }, 30000);
  window.addEventListener("pagehide", leave);
  window.addEventListener("pageshow", (e) => { if (e.persisted) location.reload(); });
  window.RoomAPI = {
    join: async function () {
      const data = await lobby("join");
      joined = true;
      return data.self;
    },
    lobby,
    leave,
    enter: function (current) { match = current; },
    back: async function () {
      if (!match) return lobby("list");
      const data = await lobby("back", { id: match.id });
      if (!data.error) match = null;
      return data;
    },
  };
  window.GameAPI = {
    multiplayer: true,
    get side() { return match?.side || 1; },
    start: () => play("state", match.id),
    state: (id) => play("state", id),
    move: (id, move) => play("move", id, move),
    claim: (id) => play("claim", id),
    resign: (id = match.id) => play("resign", id),
  };
})();
