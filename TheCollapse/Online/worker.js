// The shared leaderboard: a Cloudflare Worker with a D1 database behind it. The game talks to it from
// Source/TheCollapse/Online/CollapseBoard.cpp, in the same one-line-a-run format it keeps its own scores in (RunScore::ToLine).
//
//   GET  /?most=10   the best runs, best first, one a line
//   POST /           body "player|version|run": keeps it if it is that player's best. The answer is "#place", counted from 0,
//                    and then the same list
//
// One run is kept for each player, who is only a random number that the game made up on their PC. Nothing here can tell an honest
// run from a clever forgery, because the game is open for anybody to read. It turns away what could not have happened, and anybody
// who sends too many.

const MOST = 50;
const AN_HOUR = 30; // runs from one address
const CLASSES = ["Novice", "Miner", "Archer", "Mage", "Brawler"];
const ORDER = "won DESC, floor DESC, bosses DESC, gold DESC, seconds ASC, id ASC";

const text = (body, status = 200) => new Response(body, { status, headers: { "content-type": "text/plain; charset=utf-8", "cache-control": "no-store" } });

const whole = (part, low, high) => {
  if (!/^\d{1,9}$/.test(part)) return null;
  const n = Number(part);
  return n >= low && n <= high ? n : null;
};

const clean = (part, longest) => [...part.replace(/[\p{C}|]/gu, " ").replace(/\s+/g, " ").trim()].slice(0, longest).join("");

export function read(body) {
  const parts = body.split("|");
  if (parts.length !== 13) return null;
  const [id, version, won, floor, level, gold, bosses, kills, seconds, when, job, name, ending] = parts;
  const run = {
    id: /^[0-9A-F]{32}$/.test(id) ? id : null,
    version: /^\d\.\d{3}$/.test(version) ? version : null,
    won: whole(won, 0, 1),
    floor: whole(floor, 1, 10),
    level: whole(level, 1, 99),
    gold: whole(gold, 0, 500000),
    bosses: whole(bosses, 0, 10),
    kills: whole(kills, 0, 5000),
    seconds: whole(seconds, 0, 30000),
    day: /^\d{2}\.\d{2}\.\d{4}$/.test(when) ? when : null,
    job: CLASSES.includes(job) ? job : null,
    name: clean(name, 32) || "Nobody",
    ending: clean(ending, 90),
  };
  if (Object.values(run).some((value) => value === null)) return null;
  // Nobody gets down ten floors in a minute, or out from anywhere but the last of them.
  if (run.seconds < (run.floor - 1) * 10 || (run.won && (run.floor !== 10 || run.seconds < 200))) return null;
  return run;
}

export const line = (r) => [r.won, r.floor, r.level, r.gold, r.bosses, r.kills, r.seconds, r.day, r.job, r.name, r.ending].join("|");

export function beats(a, b) {
  for (const key of ["won", "floor", "bosses", "gold"]) if (a[key] !== b[key]) return a[key] > b[key];
  return a.seconds < b.seconds;
}

async function best(env, most) {
  const { results } = await env.DB.prepare(`SELECT * FROM runs ORDER BY ${ORDER} LIMIT ?`).bind(most).all();
  return results.map(line).join("\n");
}

async function tooMany(env, request) {
  const hour = Math.floor(Date.now() / 3600000);
  const from = `${request.headers.get("cf-connecting-ip") ?? ""}/${hour}/${env.SALT ?? ""}`;
  const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(from)));
  const who = [...hash.slice(0, 12)].map((b) => b.toString(16).padStart(2, "0")).join("");
  await env.DB.prepare("DELETE FROM knocks WHERE hour < ?").bind(hour).run();
  await env.DB.prepare("INSERT INTO knocks (who, hour, times) VALUES (?, ?, 1) ON CONFLICT (who) DO UPDATE SET times = times + 1").bind(who, hour).run();
  const row = await env.DB.prepare("SELECT times FROM knocks WHERE who = ?").bind(who).first();
  return row.times > AN_HOUR;
}

export default {
  async fetch(request, env) {
    try {
      const most = Math.min(MOST, Math.max(1, Number(new URL(request.url).searchParams.get("most")) || 10));
      if (request.method === "GET") return text(await best(env, most));
      if (request.method !== "POST") return text("Only GET and POST", 405);
      if (Number(request.headers.get("content-length") ?? 0) > 600) return text("Too long", 413);
      const body = await request.text();
      const run = body.length <= 600 ? read(body.trim()) : null;
      if (!run) return text("Not a run", 400);
      if (await tooMany(env, request)) return text("Too many runs from there. Try again in an hour", 429);
      const old = await env.DB.prepare("SELECT * FROM runs WHERE id = ?").bind(run.id).first();
      if (!old || beats(run, old)) {
        await env.DB.prepare(`INSERT OR REPLACE INTO runs (id, version, won, floor, level, gold, bosses, kills, seconds, day, job, name, ending)
          VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`)
          .bind(run.id, run.version, run.won, run.floor, run.level, run.gold, run.bosses, run.kills, run.seconds, run.day, run.job, run.name, run.ending).run();
      }
      const place = await env.DB.prepare(`SELECT place FROM (SELECT id, ROW_NUMBER() OVER (ORDER BY ${ORDER}) - 1 AS place FROM runs) WHERE id = ?`).bind(run.id).first();
      return text(`#${place.place}\n${await best(env, most)}`);
    } catch (error) {
      console.error(error);
      return text("Something fell on it", 500);
    }
  },
};
