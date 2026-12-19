// Vercel serverless function: POST /api/clinic
const { handle } = require("../lib/clinicRunner");

module.exports = async (req, res) => {
  try {
    const body = typeof req.body === "string" ? JSON.parse(req.body || "{}") : req.body || {};
    res.status(200).json(await handle(req.method === "POST" ? body : { action: "state", time: { hour: 9, minute: 0 } }));
  } catch (e) {
    res.status(500).json({ ok: false, messages: ["[!] Server error: " + e.message] });
  }
};
