// Create a WebSocket server on port 3000
const WebSocket = require("ws");

const PORT = Number(process.env.PORT || 3000);

const wss = new WebSocket.Server({
  port: PORT,
  host: "0.0.0.0"
});

console.log(`WebSocket server is running on port ${PORT}`);

// Connection event handler
wss.on('connection', (ws) => {
  console.log('New client connected');
  
  // Send a welcome message to the client
  ws.send('Welcome to the WebSocket server!');
//   ws.send('Url = ws://localhost' + PORT);

  // Message event handler
  ws.on('message', (message) => {
	console.log(`Received: ${message}`);
	// Echo the message back to the client
	ws.send(`Server received: ${message}`);
  });

  // Close event handler
  ws.on('close', () => {
	console.log('Client disconnected');
  });
});