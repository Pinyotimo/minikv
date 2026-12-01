import { useEffect, useState, type FormEvent } from "react";

const API = "http://127.0.0.1:8787/api";

type Item = { key: string; value: string; ttl: number };
type Stats = { keys: number; commands: number; clients: number; uptimeSeconds: number };

export default function App() {
  const [items, setItems] = useState<Item[]>([]);
  const [stats, setStats] = useState<Stats | null>(null);
  const [online, setOnline] = useState(true);
  const [cmd, setCmd] = useState("");
  const [log, setLog] = useState<string[]>([]);

  useEffect(() => {
    let alive = true;
    const poll = async () => {
      try {
        const [k, s] = await Promise.all([
          fetch(`${API}/keys`).then((r) => r.json()),
          fetch(`${API}/stats`).then((r) => r.json()),
        ]);
        if (!alive) return;
        setItems((k as Item[]).sort((a, b) => a.key.localeCompare(b.key)));
        setStats(s as Stats);
        setOnline(true);
      } catch {
        if (alive) setOnline(false);
      }
    };
    poll();
    const id = setInterval(poll, 1000);
    return () => {
      alive = false;
      clearInterval(id);
    };
  }, []);

  async function send(line: string) {
    try {
      const r = await fetch(`${API}/command`, {
        method: "POST",
        headers: { "Content-Type": "text/plain" },
        body: line,
      });
      const { reply } = (await r.json()) as { reply: string };
      setLog((l) => [`> ${line}`, reply.trimEnd(), ...l].slice(0, 50));
    } catch {
      setLog((l) => ["server unreachable", ...l]);
    }
  }

  function onSubmit(e: FormEvent) {
    e.preventDefault();
    const line = cmd.trim();
    if (!line) return;
    setCmd("");
    send(line);
  }

  return (
    <main>
      <h1>minikv {online ? "🟢" : "🔴"}</h1>

      {stats && (
        <section className="stats">
          <div><b>{stats.keys}</b> keys</div>
          <div><b>{stats.commands}</b> commands</div>
          <div><b>{stats.clients}</b> TCP clients</div>
          <div><b>{stats.uptimeSeconds}s</b> uptime</div>
        </section>
      )}

      <form onSubmit={onSubmit}>
        <input
          value={cmd}
          onChange={(e) => setCmd(e.target.value)}
          placeholder="SET name steve"
          autoFocus
        />
        <button type="submit">Run</button>
      </form>

      <table>
        <thead>
          <tr><th>Key</th><th>Value</th><th>TTL</th><th /></tr>
        </thead>
        <tbody>
          {items.length === 0 && (
            <tr><td colSpan={4}>(empty)</td></tr>
          )}
          {items.map((it) => (
            <tr key={it.key}>
              <td>{it.key}</td>
              <td>{it.value}</td>
              <td>{it.ttl < 0 ? "none" : `${it.ttl}s`}</td>
              <td><button onClick={() => send(`DEL ${it.key}`)}>Delete</button></td>
            </tr>
          ))}
        </tbody>
      </table>

      <pre className="log">{log.join("\n")}</pre>
    </main>
  );
}