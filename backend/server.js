const WebSocket = require("ws");

const PORT = Number(process.env.PORT || 3000);

const wss = new WebSocket.Server({
  port: PORT,
  host: "0.0.0.0",
});

const clients = new Set();
let arduino = null;

console.log(`WebSocket server is running on port ${PORT}`);

function sendToBrowsers(message) {
  for (const client of clients) {
	if (
	  client !== arduino &&
	  client.readyState === WebSocket.OPEN
	) {
	  client.send(message);
	}
  }
}

function heartbeat() {
  this.isAlive = true;
}

wss.on("connection", (ws) => {
  clients.add(ws);
  ws.isAlive = true;
  ws.on("pong", heartbeat);

  console.log(`New client connected. Clients: ${clients.size}`);

  ws.send("Welcome to the WebSocket server!");

  if (arduino && arduino.readyState === WebSocket.OPEN) {
	ws.send("__arduino:online");
  } else {
	ws.send("__arduino:offline");
  }

  ws.on("message", (message) => {
	const text = message.toString();

	console.log(`Received: ${text}`);

	if (text === "__client:arduino") {
	  arduino = ws;
	  console.log("Arduino is online");
	  sendToBrowsers("__arduino:online");
	  return;
	}

	if (ws === arduino) {
	  sendToBrowsers(text);
	  return;
	}

	if (arduino && arduino.readyState === WebSocket.OPEN) {
	  arduino.send(text);
	}
  });

  ws.on("close", () => {
	clients.delete(ws);

	if (ws === arduino) {
	  arduino = null;
	  console.log("Arduino disconnected");
	  sendToBrowsers("__arduino:offline");
	}

	console.log(`Client disconnected. Clients: ${clients.size}`);
  });

  ws.on("error", (error) => {
	console.error("WebSocket error:", error.message);
  });
});

// Kontrollér forbindelser hvert 5. sekund
const heartbeatTimer = setInterval(() => {
  for (const ws of wss.clients) {
	if (ws.isAlive === false) {
	  ws.terminate();
	  continue;
	}

	ws.isAlive = false;
	ws.ping();
  }
}, 5000);

wss.on("close", () => {
  clearInterval(heartbeatTimer);
});