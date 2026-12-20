/* /play dùng phiên do server cấp. /lobby là bản thử hai tab. */
(function () {
  "use strict";
  const online = location.pathname === "/play";
  async function fetchJson(path, values, options) {
    const response = await fetch(path + "?" + new URLSearchParams(values), {
      cache: "no-store",
      ...options,
    });
    if (!response.ok) {
      const error = new Error("HTTP " + response.status);
      error.status = response.status;
      throw error;
    }
    return response.json();
  }

  function validScore(score) {
    return Number.isInteger(score?.before) && Number.isInteger(score?.after);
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
    if (data.ended) {
      if (![1, 0, -1].includes(data.winner)) throw new Error("Invalid winner");
      if (online || location.pathname === "/lobby") {
        if (!validScore(data.scores?.white) || !validScore(data.scores?.black))
          throw new Error("Missing final scores");
      } else if (!Number.isInteger(data.whiteDelta)) {
        throw new Error("Missing practice score");
      }
    }
    return data;
  }
  if (!online && location.pathname !== "/lobby") {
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
  let key = online ? "" : crypto.randomUUID().replaceAll("-", "");
  if (online) {
    window.AccountAPI = async function (action, username, password) {
      const response = await fetch("/api/" + action, {
        method: "POST",
        body: username + "\n" + password,
      });
      if (!response.ok) throw { status: response.status };
      const data = await response.json();
      key = data.key;
      joined = true;
      return data.self;
    };
  }
  let match = null,
    joined = false,
    readingResult = false;

  function room(action, values = {}) {
    return fetchJson("/api/room/" + action, values, {
      method: "POST",
      headers: online ? { "X-Session": key } : { "X-Lab-Key": key },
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
    async fetchLog(id, size) {
      const response = await fetch("/api/room/log?id=" + id, {
        headers: { "X-Session": key },
        cache: "no-store",
        signal: AbortSignal.timeout(15000),
      });
      if (!response.ok || response.headers.get("Content-Length") !== String(size))
        throw new Error("Invalid log response");
      const blob = await response.blob();
      if (!blob.size || blob.size !== size) throw new Error("Incomplete log");
      return blob;
    },
    history: (values) => room("history", values),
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
