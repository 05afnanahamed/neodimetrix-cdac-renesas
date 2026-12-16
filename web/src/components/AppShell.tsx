import * as Dialog from "@radix-ui/react-dialog";
import { useQuery } from "@tanstack/react-query";
import { Activity, Bell, Cpu, FileClock, GaugeCircle, LogOut, Menu, Moon, Radio, Sun, Users, X } from "lucide-react";
import { ReactNode, useEffect, useState } from "react";
import { NavLink, Outlet } from "react-router-dom";
import { api } from "../lib/api";
import { useAuth } from "../lib/auth";
import { useLive } from "../lib/live";
import { NOTICE } from "../lib/format";
import { Button, cn } from "./ui";

const nav = [
  { to: "/", label: "Dashboard", icon: GaugeCircle, end: true },
  { to: "/alerts", label: "Alerts", icon: Bell, badge: true },
  { to: "/children", label: "Children", icon: Users },
  { to: "/devices", label: "Devices", icon: Cpu },
  { to: "/qa", label: "Device QA", icon: Activity },
  { to: "/audit", label: "Audit log", icon: FileClock, admin: true },
];

function Nav({ onNav }: { onNav?: () => void }) {
  const { me } = useAuth();
  const k = useQuery({ queryKey: ["kpis"], queryFn: () => api("/stats/kpis") });
  const open = (k.data?.open_sam ?? 0) + (k.data?.open_mam ?? 0) + (k.data?.open_trend ?? 0);
  return (
    <nav aria-label="Main" className="grid gap-1">
      {nav.filter((n) => !n.admin || me?.role === "admin").map((n) => (
        <NavLink key={n.to} to={n.to} end={n.end} onClick={onNav}
          className={({ isActive }) => cn("flex min-h-11 items-center gap-3 rounded-md px-4 font-medium", isActive ? "bg-accent text-accent-fg" : "text-fg hover:bg-muted")}>
          <n.icon size={18} aria-hidden /> <span className="flex-1">{n.label}</span>
          {n.badge && open > 0 && <span className="rounded-full bg-danger px-2 text-caption text-surface" aria-label={`${open} open alerts`}>{open}</span>}
        </NavLink>
      ))}
    </nav>
  );
}

export function AppShell() {
  const { me, logout, readOnly } = useAuth();
  const [drawer, setDrawer] = useState(false);
  const [dark, setDark] = useState(() => localStorage.getItem("ndm_theme") === "dark" || (!localStorage.getItem("ndm_theme") && matchMedia("(prefers-color-scheme: dark)").matches));
  useEffect(() => { document.documentElement.classList.toggle("dark", dark); localStorage.setItem("ndm_theme", dark ? "dark" : "light"); }, [dark]);
  const live = useLive(true);
  const side: ReactNode = (
    <div className="flex h-full flex-col gap-6 p-4">
      <div>
        <div className="text-title">Neo Dimetrix</div>
        <div className="text-caption text-sub">{me?.instance}</div>
      </div>
      <Nav onNav={() => setDrawer(false)} />
      <div className="mt-auto grid gap-2">
        <div className="rounded-md bg-muted p-2 text-caption text-sub">{me?.email}<br />Role: {me?.role}</div>
        <Button v="outline" onClick={() => setDark(!dark)} aria-pressed={dark}>{dark ? <Sun size={16} aria-hidden /> : <Moon size={16} aria-hidden />} {dark ? "Light" : "Dark"} mode</Button>
        <Button v="ghost" onClick={logout}><LogOut size={16} aria-hidden /> {readOnly ? "Leave demo" : "Sign out"}</Button>
      </div>
    </div>
  );
  return (
    <div className="flex min-h-full">
      <a href="#main" className="sr-only focus:not-sr-only focus:absolute focus:left-2 focus:top-2 focus:z-50 focus:rounded-md focus:bg-surface focus:p-2">Skip to content</a>
      <aside className="sticky top-0 hidden h-screen w-60 shrink-0 border-r border-line bg-muted/50 md:block">{side}</aside>
      <div className="flex min-w-0 flex-1 flex-col">
        <header className="sticky top-0 z-30 flex items-center gap-2 border-b border-line bg-surface px-4 py-2">
          <Dialog.Root open={drawer} onOpenChange={setDrawer}>
            <Dialog.Trigger asChild><Button v="ghost" className="md:hidden" aria-label="Open menu"><Menu size={20} /></Button></Dialog.Trigger>
            <Dialog.Portal>
              <Dialog.Overlay className="fixed inset-0 z-40 bg-black/50" />
              <Dialog.Content className="fixed inset-y-0 left-0 z-50 w-72 border-r border-line bg-surface">
                <Dialog.Title className="sr-only">Menu</Dialog.Title>
                <Dialog.Description className="sr-only">Main navigation</Dialog.Description>
                <Dialog.Close asChild><Button v="ghost" className="absolute right-2 top-2" aria-label="Close menu"><X size={18} /></Button></Dialog.Close>
                {side}
              </Dialog.Content>
            </Dialog.Portal>
          </Dialog.Root>
          <div className="flex-1 text-caption text-sub" role="note">{NOTICE} Trend thresholds need clinical validation.</div>
          <span className="inline-flex items-center gap-1 text-caption text-sub" title={live ? "Live updates connected" : "Live stream unavailable: refreshing every 15 s"}>
            <Radio size={14} className={live ? "text-ok" : "text-sub"} aria-hidden /> {live ? "Live" : "Polling"}
          </span>
        </header>
        {readOnly && <div role="status" className="border-b border-warn/40 bg-warn/10 px-4 py-2 text-caption text-warn">Read-only demo with synthetic data: look around freely, nothing can be changed. <button className="font-semibold underline" onClick={logout}>Staff sign in</button></div>}
        <main id="main" className="mx-auto w-full max-w-7xl flex-1 p-4 md:p-8"><Outlet /></main>
      </div>
    </div>
  );
}
