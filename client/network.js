/* Local C HTTP adapters for timed games and two-tab lobby tests. */
(function () {
  "use strict";
  async function fetchJson(path, values, options) {
    const response = await fetch(path + "?" + new URLSearchParams(values), {
      cache: "no-store",
      ...options,
    });
    if (!response.ok) throw new Error("HTTP " + response.status);
    return response.json();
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
  if (location.pathname !== "/lobby") {
    async function practice(action, values) {
      const path = action ? "/api/game/" + action : "/api/game";
      const data = await fetchJson(path, values, {
        method: action ? "POST" : "GET",
      });
      return validateGame(data);
    }

    window.GameAPI = {
      start: (durationMs, replace = 0) =>
        practice("start", { scenario: "initial", durationMs, replace }),
      state: (id) => practice("", { id }),
      move: (id, move) => practice("move", { id, move }),
      claim: (id) => practice("claim", { id }),
      resign: (id) => practice("resign", { id }),
    };
    return;
  }

  // One key per tab. Keep it out of URLs.
  const key = crypto.randomUUID().replaceAll("-", "");
  let match = null,
    joined = false,
    readingResult = false;

  function room(action, values = {}) {
    return fetchJson("/api/room/" + action, values, {
      method: "POST",
      headers: { "X-Lab-Key": key },
      keepalive: action === "leave",
      signal: AbortSignal.timeout(5000),
    });
  }

  async function lobby(action, values) {
    const data = await room(action, values);
    if (
      !Number.isInteger(data.self?.id) ||
      !Array.isArray(data.players) ||
      !Array.isArray(data.invites) ||
      (data.match &&
        (!/^\d+$/.test(data.match.id) || ![1, -1].includes(data.match.side)))
    ) {
      throw new Error("Invalid lobby response");
    }
    return data;
  }
  async function play(action, id, move) {
    const data = await room(action, move ? { id, move } : { id });
    if (String(data.id) !== String(id)) throw new Error("Unexpected game ID");
    validateGame(data);
    if (match && String(data.id) === String(match.id) && data.ended)
      readingResult = true;
    return data;
  }

  function leave() {
    if (!joined) return;
    joined = false;
    void room("leave").catch(() => {}); // Server also expires inactive tabs.
  }
  // A player reading a result still owns the session. Avoid fetching the log again.
  setInterval(() => {
    if (joined && match && readingResult) void room("ping").catch(() => {});
  }, 30000);
  window.addEventListener("pagehide", leave);
  window.addEventListener("pageshow", (e) => {
    if (e.persisted) location.reload();
  });
  window.RoomAPI = {
    join: async function () {
      const data = await lobby("join");
      joined = true;
      return data.self;
    },
    lobby,
    leave,
    enter(current) {
      match = current;
      readingResult = false;
    },
    back: async function () {
      if (!match) return lobby("list");
      const data = await lobby("back", { id: match.id });
      if (!data.error) match = null;
      return data;
    },
  };
  window.GameAPI = {
    multiplayer: true,
    get side() {
      return match?.side || 1;
    },
    start: () => play("state", match.id),
    state: (id) => play("state", id),
    move: (id, move) => play("move", id, move),
    claim: (id) => play("claim", id),
    resign: (id = match.id) => play("resign", id),
  };
})();
