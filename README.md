# minikv
# minikv

A mini Redis clone written in C++17, with a TCP server, an HTTP API and a React dashboard. I built it to learn C++ and how a networked, multi-threaded server fits together, working from a command-line core up to a web UI.

![status](https://img.shields.io/badge/status-learning%20project-blue)

## What it does

- In-memory key-value store with string keys and values
- Key expiry with `EXPIRE` and `TTL`
- Persistence to a file, with TTLs that survive restarts
- Quoted values with spaces: `SET greeting "hello world"`
- TCP server that speaks a Redis-like, line-based text protocol
- HTTP/JSON API for browser clients
- React dashboard: live key table, TTL countdown, stats, delete buttons and a command box

## Architecture

```
React dashboard (Vite, :5173)
        |  HTTP / JSON (polling)
        v
minikv_server ── HTTP API (cpp-httplib, :8787) ─┐
        |                                       ├─> execute() ─> Store (mutex + hash map) ─> minikv.db
        └── TCP server (Asio, :6380) ───────────┘
                one thread per client
```

Both servers call the same `execute()` function, so the CLI, TCP clients and the dashboard share one command parser and one `Store`.

| File | Role |
|---|---|
| `src/store.h/.cpp` | Thread-safe key-value store, expiry, save/load |
| `src/commands.h/.cpp` | Tokenizer (quote-aware) and command dispatcher |
| `src/server.cpp` | TCP server, autosave thread, starts the HTTP API |
| `src/http_api.h/.cpp` | REST endpoints and CORS |
| `src/main.cpp` | Interactive CLI (`minikv.exe`) |
| `ui/` | React + TypeScript dashboard |

## Requirements

- Git (CMake downloads Asio and cpp-httplib automatically)
- CMake 3.16 or newer
- A C++17 compiler (tested with MSVC 2022 on Windows)
- Node.js, for the dashboard

## Build and run

```powershell
cmake -S . -B build
cmake --build build
.\build\Debug\minikv_server.exe
```

Defaults: TCP on 6380, HTTP on 8787. Override with `minikv_server.exe <tcpPort> <httpPort>`.

Dashboard, in a second terminal:

```powershell
cd ui
npm install
npm run dev
```

Open <http://localhost:5173>. Use `localhost`, not `127.0.0.1`, because the server's CORS policy only allows that origin.

Interactive CLI without any networking:

```powershell
.\build\Debug\minikv.exe
```

## Commands

| Command | Reply |
|---|---|
| `SET key value` | `OK` |
| `GET key` | the value, or `(nil)` |
| `DEL key` | `(integer) 1` if deleted, else `0` |
| `EXISTS key` | `(integer) 1` or `0` |
| `EXPIRE key seconds` | `(integer) 1` if the key exists, else `0` |
| `TTL key` | seconds left, `-1` no expiry, `-2` missing |
| `KEYS` | all live keys, in no particular order |
| `FLUSHALL` | `OK`, deletes everything |
| `SAVE` | `OK`, writes `minikv.db` now |
| `QUIT` / `EXIT` | closes the session |

Quote values that contain spaces: `SET greeting "hello world"`. Inside quotes, `\"` is a quote, `\\` a backslash and `\n` a newline.

Try it over TCP (PowerShell):

```powershell
$c = [Net.Sockets.TcpClient]::new("127.0.0.1", 6380)
$w = [IO.StreamWriter]::new($c.GetStream()); $w.AutoFlush = $true
$r = [IO.StreamReader]::new($c.GetStream())
$w.WriteLine("SET a 1"); $r.ReadLine()
$w.WriteLine("GET a");   $r.ReadLine()
$c.Close()
```

## HTTP API

| Method and path | Body | Response |
|---|---|---|
| `GET /api/keys` | none | `[{"key":"a","value":"1","ttl":-1}]` |
| `GET /api/stats` | none | `{"keys":1,"commands":4,"clients":0,"uptimeSeconds":120}` |
| `POST /api/command` | one raw command line | `{"reply":"OK\n"}` |

```powershell
curl.exe -X POST --data "SET a 1" http://127.0.0.1:8787/api/command
curl.exe http://127.0.0.1:8787/api/keys
```

## Design notes

- **Concurrency:** one `std::mutex` guards the whole store, and each public method takes it through `std::lock_guard`. The private `find()` assumes the lock is already held, which avoids a deadlock.
- **Expiry:** lazy. Expired keys are removed when they are read or listed, and a snapshot or save drops them too. There is no background sweeper.
- **Clocks:** in memory, expiry uses `steady_clock`, which is safe against clock changes. On disk it is stored as wall-clock Unix seconds and converted back on load, because a `steady_clock` value means nothing after a restart.
- **Persistence:** each line of `minikv.db` is `"key" "value" expiryUnixSeconds`, with `-1` meaning no expiry. Saves go to a `.tmp` file and are renamed into place, so a crash mid-write cannot corrupt the existing file. Older unquoted files still load.
- **Autosave:** every 30 seconds, plus on `SAVE` and when the CLI exits.
- **Networking:** blocking Asio sockets with one thread per client. That is simple and good for learning, but it would not scale to thousands of connections.
- **Headers:** Asio and cpp-httplib live in separate source files because both pull in Winsock headers and clash if included together.

## Limitations

- No authentication. Both servers bind to `127.0.0.1` only, and CORS allows only the Vite dev origin, but `POST /api/command` runs any command, including `FLUSHALL`
- Stopping the server with Ctrl+C can lose up to 30 seconds of changes
- Values are strings only, with no `INCR`, lists or hashes
- `KEYS` and the dashboard snapshot scan every key
- Thread-per-connection TCP model

## Roadmap

- `INCR`, `SET key value EX n`
- Save on Ctrl+C (shutdown handler)
- Unit tests for `Store`
- WebSocket push instead of dashboard polling
- Async I/O with a thread pool

## What I learned

Headers vs source files, the STL (`unordered_map`, `optional`, `chrono`), RAII with mutexes, a hand-written tokenizer, atomic file writes, TCP sockets with Asio, CMake with `FetchContent`, and CORS between a Vite app and a C++ API.
