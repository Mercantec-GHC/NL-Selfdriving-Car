const WebSocket = require("ws");

const PORT = Number(process.env.PORT || 3000);

const wss = new WebSocket.Server({
  port: PORT,
  host: "0.0.0.0",
});

const clients = new Set();

console.log(`WebSocket server is running on port ${PORT}`);

wss.on("connection", (ws) => {
  clients.add(ws);

  console.log(`New client connected. Clients: ${clients.size}`);

  ws.send("Welcome to the WebSocket server!");

  ws.on("message", (message) => {
	const text = message.toString();

	console.log(`Received: ${text}`);

	// Send beskeden til alle andre klienter
	for (const client of clients) {
	  if (
		client !== ws &&
		client.readyState === WebSocket.OPEN
	  ) {
		client.send(text);
	  }
	}
  });

  ws.on("close", () => {
	clients.delete(ws);
	console.log(`Client disconnected. Clients: ${clients.size}`);
  });

  ws.on("error", (error) => {
	console.error("WebSocket error:", error.message);
	clients.delete(ws);
  });
});