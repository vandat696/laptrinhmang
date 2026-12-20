/* /play dùng phiên do server cấp. /lobby là bản thử hai tab. */
(function () {
  "use strict";
  const online = location.pathname === "/play";
  const multiplayer = online || location.pathname === "/lobby";

  async function fetchJson(path, options, values) {
    const query = values ? new URLSearchParams(values).toString() : "";
    const response = await fetch(query ? path + "?" + query : path, {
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

  function validPlayer(player) {
    return (
      Number.isSafeInteger(player?.id) &&
      player.id > 0 &&
      typeof player.name === "string" &&
      player.name.length > 0 &&
      Number.isInteger(player.rank) &&
      player.rank > 0 &&
      Number.isInteger(player.score)
    );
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
      if (multiplayer) {
        if (!validScore(data.scores?.white) || !validScore(data.scores?.black))
          throw new Error("Missing final scores");
      } else if (!Number.isInteger(data.whiteDelta)) {
        throw new Error("Missing practice score");
      }
    }
    return data;
  }
  if (!multiplayer) {
    async function practice(action, values) {
      const path = action ? "/api/game/" + action : "/api/game";
      const method = action ? "POST" : "GET";
      const data = await fetchJson(path, { method }, values);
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
  let match = null;
  let joined = false;
  let readingResult = false;

  if (online) {
    window.AccountAPI = async function (action, username, password) {
      const data = await fetchJson("/api/" + action, {
        method: "POST",
        body: username + "\n" + password,
        signal: AbortSignal.timeout(10000),
      });
      if (!/^[0-9a-f]{32}$/.test(data.key) || !validPlayer(data.self))
        throw new Error("Invalid account response");
      key = data.key;
      joined = true;
      return data.self;
    };
  }

  function room(action, values) {
    const options = {
      method: "POST",
      headers: online ? { "X-Session": key } : { "X-Lab-Key": key },
      keepalive: action === "leave",
      signal: AbortSignal.timeout(5000),
    };
    return fetchJson("/api/room/" + action, options, values);
  }

  async function lobby(action, values) {
    const data = await room(action, values);
    if (
      !validPlayer(data.self) ||
      !Array.isArray(data.players) ||
      !data.players.every(validPlayer) ||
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

  async function leave() {
    if (!joined) return true;
    joined = false;
    try {
      await room("leave");
      return true;
    } catch (error) {
      // An already expired session also allows immediate login.
      return error.status === 404;
    } finally {
      if (online) key = "";
      match = null;
      readingResult = false;
    }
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
      const length = Number(response.headers.get("Content-Length"));
      if (!response.ok || !length || (size !== undefined && length !== size))
        throw new Error("Invalid log response");
      const blob = await response.blob();
      if (!blob.size || blob.size !== length) throw new Error("Incomplete log");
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
