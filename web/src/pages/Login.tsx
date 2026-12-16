import { useEffect, useState } from "react";
import { api } from "../lib/api";
import { Link, Navigate } from "react-router-dom";
import { useAuth } from "../lib/auth";
import { Button, Card, Field, Input } from "../components/ui";
import { NOTICE } from "../lib/format";

export default function Login() {
  const { me, login, guest } = useAuth();
  const [demo, setDemo] = useState(false);
  useEffect(() => { api("/public/info", { auth: false }).then((i: any) => setDemo(!!i.demo)).catch(() => {}); }, []);
  const [email, setEmail] = useState(""); const [pw, setPw] = useState("");
  const [err, setErr] = useState(""); const [busy, setBusy] = useState(false);
  if (me && me.role !== "parent") return <Navigate to="/" replace />;
  const submit = async (e: React.FormEvent) => {
    e.preventDefault(); setBusy(true); setErr("");
    try { await login(email, pw); } catch (x: any) { setErr(x.message || "Sign in failed"); } finally { setBusy(false); }
  };
  return (
    <div className="grid min-h-full place-items-center p-4">
      <Card className="w-full max-w-md">
        <h1 className="mb-1 text-display">Neo Dimetrix</h1>
        <p className="mb-6 text-sub">Health staff sign in. {NOTICE}</p>
        <form onSubmit={submit} className="grid gap-4">
          <Field label="Email"><Input type="email" autoComplete="username" required value={email} onChange={(e) => setEmail(e.target.value)} /></Field>
          <Field label="Password"><Input type="password" autoComplete="current-password" required value={pw} onChange={(e) => setPw(e.target.value)} /></Field>
          {err && <div role="alert" className="rounded-md border border-danger/40 bg-danger/10 p-2 text-danger">{err}</div>}
          <Button type="submit" disabled={busy}>{busy ? "Signing in..." : "Sign in"}</Button>
        </form>
        {demo && <Button v="outline" className="mt-4 w-full" onClick={() => guest().catch((x: any) => setErr(x.message))}>Open the demo (no password, read-only)</Button>}
        <p className="mt-6 text-center text-sub">Parent or guardian? <Link className="font-medium text-accent underline" to="/parent">Open the parent view</Link></p>
      </Card>
    </div>
  );
}
