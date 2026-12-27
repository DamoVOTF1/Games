// node Online/test.mjs - runs the leaderboard against a database in memory.
import { DatabaseSync } from "node:sqlite";
import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import board from "./worker.js";

const db = new DatabaseSync(":memory:");
db.exec(readFileSync(new URL("./schema.sql", import.meta.url), "utf8"));
const DB = { prepare: (sql) => { const s = db.prepare(sql); let args = []; const me = { bind: (...a) => ((args = a), me), all: async () => ({ results: s.all(...args) }), first: async () => s.get(...args) ?? null, run: async () => s.run(...args) }; return me; } };
const env = { DB, SALT: "x" };
const id = (n) => n.toString(16).toUpperCase().padStart(32, "0");
const ask = async (most = 10) => (await board.fetch(new Request(`https://x/?most=${most}`), env)).text();
const send = async (body, ip = "1.1.1.1") => { const r = await board.fetch(new Request("https://x/", { method: "POST", body, headers: { "cf-connecting-ip": ip } }), env); return [r.status, await r.text()]; };

assert.equal(await ask(), "");
assert.deepEqual(await send(`${id(1)}|0.038|0|3|4|250|1|22|410|27.12.2026|Miner|Damo|Eaten by a grub`), [200, "#0\n0|3|4|250|1|22|410|27.12.2026|Miner|Damo|Eaten by a grub"]);
assert.match((await send(`${id(2)}|0.038|1|10|14|9000|6|90|1900|27.12.2026|Mage|Bram|Got out alive`))[1], /^#0\n1\|10/);
assert.match((await send(`${id(1)}|0.038|0|2|4|999|1|22|300|27.12.2026|Miner|Damo|Worse`))[1], /^#1\n/);
assert.ok(!(await ask()).includes("Worse"), "a worse run does not replace a better one");
assert.match((await send(`${id(1)}|0.038|0|4|5|300|1|30|600|28.12.2026|Miner|Damo|Better`))[1], /Better/);
assert.equal((await ask()).split("\n").length, 2, "one for each player");
assert.equal((await ask(1)).split("\n").length, 1);
for (const bad of ["", "hello", `${id(3)}|0.038|1|3|4|250|1|22|410|27.12.2026|Miner|X|won from floor 3`, `${id(3)}|0.038|0|9|4|250|1|22|5|27.12.2026|Miner|X|too quick`,
  `nobody|0.038|0|3|4|250|1|22|410|27.12.2026|Miner|X|no id`, `${id(3)}|0.038|0|3|4|-250|1|22|410|27.12.2026|Miner|X|y`, `${id(3)}|0.038|0|3|4|250|1|22|410|27.12.2026|Wizard|X|y`, "x".repeat(700)])
  assert.ok((await send(bad))[0] >= 400, bad.slice(0, 60));
assert.match((await send(`${id(4)}|0.038|0|1|1|0|0|0|5|27.12.2026|Novice|\u0007  \u200b|y`, "2.2.2.2"))[1], /\|Nobody\|/);
const long = "é".repeat(60);
assert.ok((await send(`${id(5)}|0.038|0|1|1|0|0|0|5|27.12.2026|Novice|${long}'); DROP TABLE runs;--|y`, "2.2.2.2"))[1].includes(`|${"é".repeat(32)}|`));
let last = 0;
for (let i = 0; i < 40; ++i) last = (await send(`${id(6)}|0.038|0|1|1|0|0|0|5|27.12.2026|Novice|Spam|y`, "3.3.3.3"))[0];
assert.equal(last, 429);
assert.equal((await send(`${id(7)}|0.038|0|1|1|0|0|0|5|27.12.2026|Novice|Else|y`, "4.4.4.4"))[0], 200);
assert.equal((await board.fetch(new Request("https://x/", { method: "DELETE" }), env)).status, 405);
console.log("The leaderboard works");
