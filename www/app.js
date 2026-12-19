const lobby = document.querySelector("#lobby");
const waiting = document.querySelector("#waiting");
const table = document.querySelector("#table");
const lobbyError = document.querySelector("#lobby-error");
const waitError = document.querySelector("#wait-error");
const tableError = document.querySelector("#table-error");

let socket;
let token = sessionStorage.getItem("np-token") || "";
let selected = new Set();
let rollKey = "";
let playing = false;
let pendingChoice = null;
let latest = null;

function send(command) {
  if (!socket || socket.readyState !== WebSocket.OPEN) {
    lobbyError.textContent = "Not connected yet.";
    return;
  }
  socket.send(JSON.stringify(command));
}

function remember(code, nextToken) {
  token = nextToken;
  sessionStorage.setItem("np-code", code);
  sessionStorage.setItem("np-token", nextToken);
}

function forget() {
  token = "";
  sessionStorage.removeItem("np-code");
  sessionStorage.removeItem("np-token");
}

function showLobby() {
  playing = false;
  pendingChoice = null;
  latest = null;
  lobby.hidden = false;
  waiting.hidden = true;
  table.hidden = true;
}

const pipsFor = {
  1: [4],
  2: [0, 8],
  3: [0, 4, 8],
  4: [0, 2, 6, 8],
  5: [0, 2, 4, 6, 8],
  6: [0, 2, 3, 5, 6, 8],
};

function makeDie(face, options) {
  const die = document.createElement(options.button ? "button" : "span");
  if (options.button) {
    die.type = "button";
    die.disabled = !options.enabled;
    die.setAttribute("aria-pressed", options.pressed ? "true" : "false");
  }
  die.className = options.small ? "die small" : "die";
  die.setAttribute("aria-label", String(face));
  if (options.scoring) {
    die.classList.add("scoring");
  }
  const on = new Set(pipsFor[face] || []);
  for (let spot = 0; spot < 9; spot += 1) {
    const pip = document.createElement("span");
    pip.className = on.has(spot) ? "pip" : "pip off";
    die.appendChild(pip);
  }
  return die;
}

function showDiceRow(element, label, dice) {
  element.replaceChildren();
  if (!dice.length) {
    element.hidden = true;
    return;
  }
  element.hidden = false;
  const text = document.createElement("span");
  text.textContent = label;
  element.appendChild(text);
  for (const face of dice) {
    element.appendChild(makeDie(face, { small: true }));
  }
}

function winnerLine(state) {
  if (state.phase !== "finished" || state.winners.length === 0) {
    return "";
  }
  const names = state.winners.map((index) => state.players[index].name);
  const score = state.players[state.winners[0]].score;
  if (names.length === 1) {
    return `${names[0]} wins with ${score}.`;
  }
  const last = names[names.length - 1];
  return `${names.slice(0, -1).join(", ")} and ${last} share the win with ${score}.`;
}

function render(state) {
  lobbyError.textContent = "";
  if (!state.started) {
    table.hidden = true;
    lobby.hidden = true;
    waiting.hidden = false;
    document.querySelector("#room-code").textContent = state.roomCode;
    document.querySelector("#seat-count").textContent =
      `${state.seated} of ${state.playerCount} seated. Dice ${state.diceCount}, ${state.roundCount} rounds.`;
    const list = document.querySelector("#seat-list");
    list.replaceChildren();
    for (const player of state.players) {
      const item = document.createElement("li");
      item.textContent = player.connected ? player.name : `${player.name} (away)`;
      list.appendChild(item);
    }
    const start = document.querySelector("#start");
    start.hidden = !state.host;
    start.disabled = !state.canStart;
    return;
  }

  lobby.hidden = true;
  waiting.hidden = true;
  table.hidden = false;
  latest = state;

  const key = JSON.stringify([state.round, state.turnIndex, state.runningTotal, state.lastRoll, state.setAside]);
  if (key !== rollKey) {
    rollKey = key;
    const yours = state.youMayAct && state.phase === "awaiting_hold";
    selected = new Set(yours ? state.scoringIndexes : []);
  }

  document.querySelector("#announcement").textContent = state.announcement;
  const shownRound = Math.min(state.round, state.roundCount);
  document.querySelector("#round-line").textContent =
    `Round ${shownRound} of ${state.roundCount}. Dice: ${state.diceCount}`;

  const board = document.querySelector("#scoreboard");
  board.replaceChildren();
  state.players.forEach((player, index) => {
    const item = document.createElement("li");
    item.textContent = `${player.name}: ${player.score}`;
    if (state.phase !== "finished" && index === state.turnIndex) {
      item.classList.add("current");
    }
    if (!player.connected) {
      item.classList.add("away");
    }
    board.appendChild(item);
  });

  const actor = state.players[state.turnIndex];
  const turn = document.querySelector("#turn-line");
  if (state.phase === "finished" || !actor) {
    turn.textContent = "";
  } else if (!actor.connected) {
    turn.textContent = `${actor.name}'s turn. Waiting for them to return.`;
  } else {
    turn.textContent = `${actor.name}'s turn.`;
  }
  document.querySelector("#running").textContent = `Running total: ${state.runningTotal}`;
  document.querySelector("#roll-points").textContent =
    state.phase === "awaiting_hold" ? `Scoring dice are worth ${state.lastRollPoints}.` : "";

  const dice = document.querySelector("#dice");
  dice.replaceChildren();
  const canPick = state.youMayAct && state.phase === "awaiting_hold";
  state.lastRoll.forEach((face, index) => {
    const button = makeDie(face, {
      button: true,
      enabled: canPick,
      pressed: selected.has(index),
      scoring: state.scoringIndexes.includes(index),
    });
    button.addEventListener("click", () => {
      if (selected.has(index)) {
        selected.delete(index);
      } else {
        selected.add(index);
      }
      render(state);
    });
    dice.appendChild(button);
  });

  showDiceRow(
    document.querySelector("#kept"),
    state.phase === "awaiting_choice" ? `Kept (${state.heldPoints})` : "",
    state.phase === "awaiting_choice" ? state.held : [],
  );
  showDiceRow(
    document.querySelector("#aside"),
    "Set aside",
    state.setAside.length || state.phase === "awaiting_choice" ? state.setAside : [],
  );
  const next = document.querySelector("#next-roll");
  if (state.phase === "awaiting_choice") {
    const noun = state.diceToRoll === 1 ? "die" : "dice";
    next.textContent = state.nextRollIsFresh
      ? `Next roll: a fresh ${state.diceToRoll} ${noun}.`
      : `Next roll: ${state.diceToRoll} ${noun}.`;
  } else {
    next.textContent = "";
  }

  const keep = document.querySelector("#keep");
  const throwAgain = document.querySelector("#throw");
  const acting = state.youMayAct && (state.phase === "awaiting_hold" || state.phase === "awaiting_choice");
  keep.hidden = !acting;
  throwAgain.hidden = !acting;
  const needsDice = state.phase === "awaiting_hold" && selected.size === 0;
  keep.disabled = pendingChoice !== null || needsDice;
  throwAgain.disabled = keep.disabled;
  document.querySelector("#winners").textContent = winnerLine(state);
  document.querySelector("#again").hidden = state.phase !== "finished";
}

function onMessage(message) {
  if (message.token && message.code) {
    remember(message.code, message.token);
    playing = true;
  } else if (!playing) {
    if (message.ok === false) {
      lobbyError.textContent = message.error || "That was refused.";
      if (message.error === "That seat is not in the room.") {
        forget();
      }
    }
    return;
  }
  if (message.ok === false) {
    pendingChoice = null;
  }
  if (message.state) {
    tableError.textContent = "";
    waitError.textContent = "";
    render(message.state);
  }
  if (message.ok === false) {
    const error = message.error || "That was refused.";
    if (!message.state || !message.state.started) {
      if (message.state) {
        waitError.textContent = error;
      } else {
        lobbyError.textContent = error;
        if (token && error === "That seat is not in the room.") {
          forget();
          showLobby();
        }
      }
    } else {
      tableError.textContent = error;
    }
    return;
  }
  if (pendingChoice && message.state && message.state.phase === "awaiting_choice" && message.state.youMayAct) {
    const choice = pendingChoice;
    pendingChoice = null;
    send({ type: "choose", token, choice });
  }
}

function connect() {
  const scheme = location.protocol === "https:" ? "wss" : "ws";
  socket = new WebSocket(`${scheme}://${location.host}/ws`);
  socket.addEventListener("open", () => {
    const code = sessionStorage.getItem("np-code");
    const saved = sessionStorage.getItem("np-token");
    if (code && saved) {
      send({ type: "reconnect", code, token: saved });
    }
  });
  socket.addEventListener("message", (event) => {
    onMessage(JSON.parse(event.data));
  });
  socket.addEventListener("close", () => {
    lobbyError.textContent = "The connection closed. Reload the page to rejoin.";
  });
}

document.querySelector("#solo-form").addEventListener("submit", (event) => {
  event.preventDefault();
  lobbyError.textContent = "";
  send({
    type: "solo",
    name: document.querySelector("#solo-name").value,
    dice: Number(document.querySelector("#solo-dice").value),
    rounds: Number(document.querySelector("#solo-rounds").value),
  });
});

document.querySelector("#create-form").addEventListener("submit", (event) => {
  event.preventDefault();
  lobbyError.textContent = "";
  send({
    type: "create",
    name: document.querySelector("#create-name").value,
    players: Number(document.querySelector("#players").value),
    dice: Number(document.querySelector("#dice-count").value),
    rounds: Number(document.querySelector("#rounds").value),
  });
});

document.querySelector("#join-form").addEventListener("submit", (event) => {
  event.preventDefault();
  lobbyError.textContent = "";
  send({
    type: "join",
    name: document.querySelector("#join-name").value,
    code: document.querySelector("#join-code").value,
  });
});

document.querySelector("#start").addEventListener("click", () => {
  send({ type: "start", token });
});

function decide(choice) {
  if (!latest || !latest.youMayAct || pendingChoice) {
    return;
  }
  if (latest.phase === "awaiting_hold") {
    if (selected.size === 0) {
      return;
    }
    pendingChoice = choice;
    send({ type: "hold", token, indexes: [...selected].sort((a, b) => a - b) });
    return;
  }
  if (latest.phase === "awaiting_choice") {
    send({ type: "choose", token, choice });
  }
}

document.querySelector("#keep").addEventListener("click", () => {
  decide("keep");
});

document.querySelector("#throw").addEventListener("click", () => {
  decide("throw");
});

document.querySelector("#again").addEventListener("click", () => {
  forget();
  rollKey = "";
  selected = new Set();
  tableError.textContent = "";
  lobbyError.textContent = "";
  showLobby();
});

connect();
