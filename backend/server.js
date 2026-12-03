const http = require("node:http");

const server = http.createServer((request, response) => {
  response.writeHead(200, {
	"Content-Type": "text/html"
  });

  response.end("Hello World!");
});

server.listen(3000, "0.0.0.0", () => {
  console.log("HTTP server is running on port 3000");
});