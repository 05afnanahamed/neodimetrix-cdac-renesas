import { useQuery } from "@tanstack/react-query";
import { AlertTriangle, CheckCircle2, HelpCircle } from "lucide-react";
import { useEffect, useState } from "react";
import { Link, useNavigate } from "react-router-dom";
import { CartesianGrid, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from "recharts";
import { api } from "../lib/api";
import { useAuth } from "../lib/auth";
import { fmtDate } from "../lib/format";
import { Lang, useT } from "../lib/i18n";
import { Button, Card, Field, Input, Skeleton } from "../components/ui";

function LangSwitch() {
  const { lang, setLang, t } = useT();
  return (
    <div className="flex items-center gap-2" role="group" aria-label={t("language")}>
      {([["en", "English"], ["ta", "தமிழ்"], ["hi", "हिन्दी"]] as [Lang, string][]).map(([l, n]) => (
        <Button key={l} v={lang === l ? "primary" : "outline"} onClick={() => setLang(l)} aria-pressed={lang === l} lang={l}>{n}</Button>))}
    </div>
  );
}
const Shell = ({ children }: { children: React.ReactNode }) => {
  const { t } = useT();
  return (
    <div className="mx-auto grid min-h-full max-w-xl content-start gap-6 p-4 md:p-8">
      <header className="flex flex-wrap items-center justify-between gap-4"><div><div className="text-title">Neo Dimetrix</div><div className="text-caption text-sub">{t("subtitle")}</div></div><LangSwitch /></header>
      {children}
      <p className="text-caption text-sub" role="note">{t("notice")}</p>
    </div>
  );
};

export function ParentLogin() {
  const { t } = useT(); const { setSession } = useAuth(); const nav = useNavigate();
  const [bcn, setBcn] = useState(""); const [dob, setDob] = useState(""); const [code, setCode] = useState("");
  const [demo, setDemo] = useState<{ bcn: string; dob: string } | null>(null);
  useEffect(() => { api("/public/info", { auth: false }).then((i: any) => i.parent_demo && setDemo(i.parent_demo)).catch(() => {}); }, []);
  const [step, setStep] = useState(1); const [dev, setDev] = useState(""); const [err, setErr] = useState(""); const [busy, setBusy] = useState(false);
  const send = async (e: React.FormEvent) => {
    e.preventDefault(); setBusy(true); setErr("");
    try { const r = await api("/parent/otp", { method: "POST", body: { bcn, dob }, auth: false }); setDev(r.dev_code || ""); setStep(2); } catch (x: any) { setErr(x.message); } finally { setBusy(false); }
  };
  const verify = async (e: React.FormEvent) => {
    e.preventDefault(); setBusy(true); setErr("");
    try { const r = await api("/parent/verify", { method: "POST", body: { bcn, dob, code }, auth: false }); await setSession(r.access_token); nav("/parent/home"); } catch { setErr(t("error_login")); } finally { setBusy(false); }
  };
  return (
    <Shell>
      <Card>
        <h1 className="mb-4 text-display">{t("login_title")}</h1>
        {step === 1 ? (
          <form onSubmit={send} className="grid gap-4">
            <Field label={t("bcn")}><Input required value={bcn} onChange={(e) => setBcn(e.target.value)} autoComplete="off" inputMode="text" /></Field>
            <Field label={t("dob")}><Input required type="date" value={dob} onChange={(e) => setDob(e.target.value)} /></Field>
            {err && <div role="alert" className="text-danger">{err}</div>}
            <Button type="submit" disabled={busy} className="text-title">{t("send_code")}</Button>
            {demo && <Button type="button" v="outline" onClick={() => { setBcn(demo.bcn); setDob(demo.dob); }}>{t("demo_fill")}</Button>}
          </form>
        ) : (
          <form onSubmit={verify} className="grid gap-4">
            <p>{t("code_sent")}</p>
            {dev && <p className="rounded-md bg-muted p-2" role="note">{t("demo_code")} <b className="text-title">{dev}</b></p>}
            <Field label={t("code")}><Input required inputMode="numeric" pattern="[0-9]{6}" maxLength={6} value={code} onChange={(e) => setCode(e.target.value)} autoComplete="one-time-code" /></Field>
            {err && <div role="alert" className="text-danger">{err}</div>}
            <Button type="submit" disabled={busy} className="text-title">{t("verify")}</Button>
            <Button type="button" v="ghost" onClick={() => { setStep(1); setCode(""); setErr(""); }}>{t("change")}</Button>
          </form>)}
      </Card>
      <Link to="/login" className="text-center text-accent underline">{t("staff")}</Link>
    </Shell>
  );
}

export function ParentHome() {
  const { t } = useT(); const { logout, me } = useAuth(); const nav = useNavigate();
  const q = useQuery({ queryKey: ["parent"], queryFn: () => api<any>("/parent/child") });
  if (me && me.role !== "parent") { nav("/"); return null; }
  const d = q.data;
  const M: Record<string, { Icon: any; text: string; msg: string; cls: string }> = {
    on_track: { Icon: CheckCircle2, text: t("on_track"), msg: t("on_track_msg"), cls: "border-ok text-ok bg-ok/10" },
    needs_attention: { Icon: AlertTriangle, text: t("attention"), msg: t("attention_msg"), cls: "border-warn text-warn bg-warn/10" },
    no_data: { Icon: HelpCircle, text: t("no_data"), msg: t("no_data_msg"), cls: "border-line text-sub bg-muted" },
  };
  const s = d && M[d.status];
  const pts = (d?.points || []).map((p: any) => ({ t: p.t * 1000, kg: p.w / 1000 }));
  const lastP = d?.points?.[d.points.length - 1]; const firstP = d?.points?.[0];
  return (
    <Shell>
      {q.isLoading ? <><Skeleton className="h-40" /><Skeleton className="h-72" /></> : q.isError ? <Card><p>{t("error_login")}</p><Button onClick={() => { logout(); nav("/parent"); }}>{t("sign_out")}</Button></Card> : d && s && <>
        <h1 className="sr-only">{t("title")}</h1>
        <section aria-live="polite" className={`rounded-lg border-2 p-6 ${s.cls}`}>
          <div className="flex items-center gap-4"><s.Icon size={48} aria-hidden /><div className="text-display">{s.text}</div></div>
          <p className="mt-4 text-title font-normal text-fg">{s.msg}</p>
        </section>
        {lastP && <Card>
          <dl className="grid grid-cols-3 gap-4 text-center">
            <div><dt className="text-caption text-sub">{t("last_visit")}</dt><dd className="text-title">{fmtDate(d.last_measured_at)}</dd></div>
            <div><dt className="text-caption text-sub">{t("weight")}</dt><dd className="text-title">{(lastP.w / 1000).toFixed(2)} {t("kg")}</dd></div>
            <div><dt className="text-caption text-sub">{t("length")}</dt><dd className="text-title">{(lastP.l / 10).toFixed(1)} {t("cm")}</dd></div>
          </dl></Card>}
        {pts.length > 0 && <Card>
          <h2 className="mb-1 text-title">{t("chart_title")}</h2>
          <p className="mb-2 text-caption text-sub">{t("chart_sum")}: {(lastP.w / 1000).toFixed(2)} {t("kg")} · {pts.length} {t("points")} · {t("change_w")}: {((lastP.w - firstP.w) / 1000 >= 0 ? "+" : "")}{((lastP.w - firstP.w) / 1000).toFixed(2)} {t("kg")}</p>
          <div className="h-64" role="img" aria-label={`${t("chart_title")}: ${(lastP.w / 1000).toFixed(2)} ${t("kg")}`}>
            <ResponsiveContainer><LineChart data={pts} margin={{ top: 8, right: 16, bottom: 24, left: 8 }}>
              <CartesianGrid /><XAxis dataKey="t" type="number" domain={["dataMin", "dataMax"]} tickFormatter={(v) => new Date(v).toLocaleDateString(undefined, { month: "short", day: "numeric" })} tickCount={5} label={{ value: t("chart_x"), position: "insideBottom", offset: -12 }} />
              <YAxis domain={["auto", "auto"]} label={{ value: t("chart_y"), angle: -90, position: "insideLeft" }} />
              <Tooltip labelFormatter={(v) => new Date(v as number).toLocaleDateString()} formatter={(v: any) => `${Number(v).toFixed(2)} ${t("kg")}`} />
              <Line dataKey="kg" stroke="rgb(var(--accent))" strokeWidth={3} dot={{ r: 5, fill: "rgb(var(--surface))", stroke: "rgb(var(--accent))", strokeWidth: 2 }} isAnimationActive={false} />
            </LineChart></ResponsiveContainer></div></Card>}
        <Button v="outline" onClick={() => { logout(); nav("/parent"); }}>{t("sign_out")}</Button>
      </>}
    </Shell>
  );
}
