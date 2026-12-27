# The shared leaderboard

A small program on Cloudflare (`worker.js`) with a database behind it (`schema.sql`). It keeps the best run of each player: floor,
level, gold, bosses, kills, time, class, what became of them, and the name they go by on Steam. A player is a random number their game
made up, and anybody can keep their runs to themselves in the options.

## Setting it up

1. Make a free account at cloudflare.com. It needs an email address, and no card.
2. Under Storage and databases, D1, create a database called `the-collapse`. In its Console, run what is in `schema.sql`.
3. Under Workers, create one called `the-collapse-leaderboard`, and paste `worker.js` in as its code.
4. In the settings of that worker, under Bindings, add the D1 database with the name `DB`. Add a secret called `SALT` with any long
   nonsense in it.
5. Put the address of the worker, starting with https://, in `address.txt` here instead of what it says, and push it. Every copy of the game
   that anybody has reads that file when it starts, so nobody needs a new version.

`node Online/test.mjs` tries it all out against a database in memory.

The game is open for anybody to read, so somebody who wants to badly enough can send in a run that never happened. The worker turns
away what is impossible and anybody who sends more than 30 an hour. To take a run off, delete its row in the D1 console.
