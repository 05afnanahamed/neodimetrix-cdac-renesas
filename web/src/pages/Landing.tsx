import { useQuery } from "@tanstack/react-query";
import { Activity, ArrowRight, Baby, Cpu, Eye, Globe2, HeartPulse, LineChart, LockKeyhole, ShieldCheck, Stethoscope, Users, WifiOff } from "lucide-react";
import { useState } from "react";
import { Link, Navigate, useNavigate } from "react-router-dom";
import { api } from "../lib/api";
import { useAuth } from "../lib/auth";
import { Button, Skeleton } from "../components/ui";

const REPO = "https://github.com/05afnanahamed/neodimetrix-cdac-renesas";
const PLATFORM: Record<string, { name: string; chip: string; points: string[] }> = {
  aries_v3: {
    name: "C-DAC ARIES v3",
    chip: "THEJAS32 · VEGA ET1031 RISC-V · 256 KB SRAM",
    points: ["ESP8266 Wi-Fi bridge and a FAT32 microSD offline queue", "Pulls each child's recent visits as a tiny CSV and runs the growth-trend check on the device", "Integer-only maths: the board has no floating-point unit"],
  },
  ra6e2: {
    name: "Renesas RA6E2 QuickConnect",
    chip: "Arm Cortex-M33 · TrustZone · 40 KB SRAM",
    points: ["DA16600 Wi-Fi Pmod, SD store-and-forward queue, standby-driven low-power design", "WHO z-score computed on the chip from a 3.6 KB table, then checked by the server (Device QA)", "API token kept in the TrustZone secure region"],
  },
};
const STEPS = [
  { icon: Baby, title: "Measure", text: "Weight and length are captured in seconds and keyed to the child's birth-certificate number." },
  { icon: WifiOff, title: "Work offline", text: "Records queue on the SD card in remote camps. Nothing is lost if the network drops." },
  { icon: Globe2, title: "Sync safely", text: "When online, records upload in bursts. Each one is acknowledged, so retries never create duplicates." },
  { icon: LineChart, title: "Act early", text: "The server computes WHO z-scores, flags SAM and MAM, and warns when a child is trending toward danger." },
];

export default function Landing() {
  const { me, guest } = useAuth(); const nav = useNavigate();
  const [busy, setBusy] = useState(false); const [err, setErr] = useState("");
  const info = useQuery({ queryKey: ["public-info"], queryFn: () => api<any>("/public/info", { auth: false }), refetchInterval: false, retry: 1 });
  if (me) return <Navigate to={me.role === "parent" ? "/parent/home" : "/"} replace />;
  const d = info.data; const plat = PLATFORM[d?.profile] ?? PLATFORM.aries_v3;
  const openDemo = async () => { setBusy(true); setErr(""); try { await guest(); nav("/"); } catch (e: any) { setErr(e.message || "Could not open the demo"); } finally { setBusy(false); } };
  return (
    <div className="min-h-full bg-bg text-fg">
      <a href="#content" className="sr-only focus:not-sr-only focus:absolute focus:left-2 focus:top-2 focus:z-50 focus:rounded-md focus:bg-surface focus:p-2">Skip to content</a>
      <header className="sticky top-0 z-30 border-b border-line bg-surface/95 backdrop-blur">
        <div className="mx-auto flex max-w-6xl items-center gap-4 px-4 py-2">
          <div className="flex items-center gap-2 text-title"><HeartPulse className="text-accent" aria-hidden /> Neo Dimetrix</div>
          <nav aria-label="Site" className="ml-auto hidden items-center gap-2 sm:flex">
            <a className="min-h-11 content-center rounded-md px-4 hover:bg-muted" href="#how">How it works</a>
            <a className="min-h-11 content-center rounded-md px-4 hover:bg-muted" href="#platform">Platform</a>
            <Link className="min-h-11 content-center rounded-md px-4 hover:bg-muted" to="/login">Staff sign in</Link>
          </nav>
          {d?.demo && <Button className="ml-auto sm:ml-0" onClick={openDemo} disabled={busy}><Eye size={16} aria-hidden /> Open live demo</Button>}
        </div>
      </header>
      <main id="content">
        <section className="mx-auto grid max-w-6xl gap-8 px-4 py-12 md:grid-cols-[1.2fr_1fr] md:py-20">
          <div>
            <p className="mb-2 inline-flex items-center gap-2 rounded-full border border-line px-4 py-1 text-caption text-sub"><Cpu size={14} aria-hidden /> {d ? plat.name : "Infant growth screening"} edition</p>
            <h1 className="text-display md:text-[44px] md:leading-[52px]">Catch child under-nutrition earlier, even without internet.</h1>
            <p className="mt-4 max-w-xl text-title font-normal text-sub">A bedside station weighs and measures an infant in seconds, scores growth against WHO standards, and syncs to a portal that health workers, clinicians and parents can read.</p>
            <div className="mt-8 flex flex-wrap gap-4">
              {d?.demo ? <Button onClick={openDemo} disabled={busy} className="text-title"><Eye size={18} aria-hidden /> {busy ? "Opening..." : "Open the live demo"} <ArrowRight size={18} aria-hidden /></Button>
                : info.isLoading ? <Skeleton className="h-11 w-56" /> : <Link to="/login"><Button className="text-title">Staff sign in <ArrowRight size={18} aria-hidden /></Button></Link>}
              <Link to="/parent"><Button v="outline" className="text-title"><Users size={18} aria-hidden /> Parent view</Button></Link>
            </div>
            {err && <p role="alert" className="mt-4 text-danger">{err}</p>}
            <p className="mt-4 text-caption text-sub">{d?.demo ? "The demo needs no password and is read-only. All children shown are synthetic." : "Authorised health staff only."} <b>Screening aid, not a diagnosis.</b></p>
          </div>
          <aside aria-label="Live numbers" className="grid content-start gap-4 rounded-lg border border-line bg-surface p-6">
            <div className="text-caption font-medium text-sub">{d?.demo ? "In this demo right now" : "Instance"}</div>
            {info.isLoading ? <Skeleton className="h-24" /> : d?.demo ? (
              <dl className="grid grid-cols-3 gap-4 text-center">
                {[["Children", d.children], ["Screenings", d.screenings], ["Devices", d.devices]].map(([k, v]) => (
                  <div key={k as string}><dd className="text-display">{v as number}</dd><dt className="text-caption text-sub">{k}</dt></div>))}
              </dl>) : <p className="text-title">{d?.title}</p>}
            <ul className="grid gap-2 text-sub">
              <li className="flex items-center gap-2"><ShieldCheck size={16} className="text-ok" aria-hidden /> WHO Child Growth Standards</li>
              <li className="flex items-center gap-2"><WifiOff size={16} className="text-ok" aria-hidden /> Offline-first with per-record acknowledgements</li>
              <li className="flex items-center gap-2"><LockKeyhole size={16} className="text-ok" aria-hidden /> Birth-certificate numbers masked by default</li>
            </ul>
          </aside>
        </section>
        <section id="how" className="border-y border-line bg-muted/50">
          <div className="mx-auto max-w-6xl px-4 py-12">
            <h2 className="mb-6 text-display">How it works</h2>
            <ol className="grid gap-4 sm:grid-cols-2 lg:grid-cols-4">
              {STEPS.map((s, i) => (
                <li key={s.title} className="rounded-lg border border-line bg-surface p-6">
                  <div className="mb-2 flex items-center gap-2 text-caption font-medium text-sub"><s.icon size={18} className="text-accent" aria-hidden /> Step {i + 1}</div>
                  <h3 className="text-title">{s.title}</h3><p className="mt-1 text-sub">{s.text}</p>
                </li>))}
            </ol>
          </div>
        </section>
        <section className="mx-auto max-w-6xl px-4 py-12">
          <h2 className="mb-6 text-display">Built for the people in the loop</h2>
          <div className="grid gap-4 md:grid-cols-3">
            {[[Activity, "Health workers", "Register a child, see who needs attention first, follow up with notes. Works from a phone."], [Stethoscope, "Clinicians", "WHO growth charts with -3 to +3 SD bands, trend warnings before a child crosses the line, CSV and PDF reports."], [Users, "Parents", "A large, simple 'On track / Needs attention' view in English, Tamil and Hindi, protected by date of birth and a one-time code."]].map(([Icon, t, p]: any) => (
              <div key={t} className="rounded-lg border border-line bg-surface p-6"><Icon className="mb-2 text-accent" aria-hidden /><h3 className="text-title">{t}</h3><p className="mt-1 text-sub">{p}</p></div>))}
          </div>
        </section>
        <section id="platform" className="border-t border-line bg-muted/50">
          <div className="mx-auto grid max-w-6xl gap-8 px-4 py-12 md:grid-cols-2">
            <div>
              <h2 className="text-display">{plat.name} edition</h2>
              <p className="mt-1 text-sub">{plat.chip}</p>
              <ul className="mt-4 grid gap-2">{plat.points.map((p) => <li key={p} className="flex gap-2"><ShieldCheck size={18} className="mt-1 shrink-0 text-accent" aria-hidden /> {p}</li>)}</ul>
            </div>
            <div className="rounded-lg border border-line bg-surface p-6">
              <h3 className="text-title">One API for every board</h3>
              <p className="mt-1 text-sub">Flat integer JSON, batches of up to 20 records, a per-record acknowledgement so the SD queue is cleared only after the server confirms. The full integration guide, a C firmware kit and a device simulator are open source.</p>
              <a className="mt-4 inline-flex min-h-11 items-center gap-2 font-medium text-accent underline" href={REPO} target="_blank" rel="noreferrer">View the source and docs <ArrowRight size={16} aria-hidden /></a>
            </div>
          </div>
        </section>
      </main>
      <footer className="border-t border-line">
        <div className="mx-auto flex max-w-6xl flex-wrap items-center justify-between gap-2 px-4 py-6 text-caption text-sub">
          <span>Neo Dimetrix · design-contest project · screening aid, not a diagnosis; trend thresholds need clinical validation.</span>
          <span className="flex gap-4"><Link className="underline" to="/login">Staff sign in</Link><Link className="underline" to="/parent">Parent view</Link></span>
        </div>
      </footer>
    </div>
  );
}
