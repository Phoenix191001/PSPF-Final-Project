// Local server: serves the built web page (dist/) and runs the C program for /api/clinic.
// Start with:  npm start   then open http://localhost:3000
const http = require("http");
const fs = require("fs");
const path = require("path");
const { handle } = require("./lib/clinicRunner");

const PORT = process.env.PORT || 3000;
const DIST = path.join(__dirname, "dist");
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".svg": "image/svg+xml", ".png": "image/png" };

http.createServer((req, res) => {
  if (req.url.startsWith("/api/clinic")) {
    let body = "";
    req.on("data", (c) => (body += c));
    req.on("end", async () => {
      let result;
      try {
        result = await handle(body ? JSON.parse(body) : {});
      } catch (e) {
        result = { ok: false, messages: ["[!] Server error: " + e.message] };
      }
      res.writeHead(200, { "Content-Type": "application/json" });
      res.end(JSON.stringify(result));
    });
    return;
  }
  let file = path.join(DIST, decodeURIComponent(req.url.split("?")[0]));
  if (!file.startsWith(DIST) || !fs.existsSync(file) || fs.statSync(file).isDirectory()) file = path.join(DIST, "index.html");
  if (!fs.existsSync(file)) {
    res.writeHead(500);
    res.end("Web page not built. Run: npm run build");
    return;
  }
  res.writeHead(200, { "Content-Type": TYPES[path.extname(file)] || "application/octet-stream" });
  fs.createReadStream(file).pipe(res);
}).listen(PORT, () => console.log(`Clinic app running at http://localhost:${PORT}`));
