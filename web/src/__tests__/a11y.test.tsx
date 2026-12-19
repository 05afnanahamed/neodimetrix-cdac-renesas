// Accessibility audit with axe-core (WCAG 2.x A/AA rules) on every page, against a RUNNING backend (demo mode on).
// Colour contrast cannot be computed in jsdom, so it is checked separately from the colour tokens (see README).
import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { cleanup, render, screen } from "@testing-library/react";
import axe from "axe-core";
import React from "react";
import { MemoryRouter } from "react-router-dom";
import { afterEach, beforeAll, describe, expect, it, vi } from "vitest";

vi.mock("recharts", async (orig) => {
  const m: any = await orig();
  return { ...m, ResponsiveContainer: ({ children }: any) => React.cloneElement(children, { width: 700, height: 320 }) };
});
import App from "../App";
import { ToastProvider } from "../components/ui";
import { AuthProvider } from "../lib/auth";
import { I18nProvider } from "../lib/i18n";
import { api, token } from "../lib/api";

const BASE = process.env.NDM_URL || "http://127.0.0.1:8000";
const realFetch = globalThis.fetch;
beforeAll(() => {
  (globalThis as any).ResizeObserver = class { observe() {} unobserve() {} disconnect() {} };
  window.matchMedia = window.matchMedia || ((q: string) => ({ matches: false, media: q, addEventListener() {}, removeEventListener() {} } as any));
  globalThis.fetch = ((u: any, i: any) => realFetch(typeof u === "string" && u.startsWith("/") ? BASE + u : u, i)) as any;
});
afterEach(cleanup);

function app(path: string) {
  const qc = new QueryClient({ defaultOptions: { queries: { retry: false } } });
  return render(<QueryClientProvider client={qc}><MemoryRouter initialEntries={[path]}><I18nProvider><AuthProvider><ToastProvider><App /></ToastProvider></AuthProvider></I18nProvider></MemoryRouter></QueryClientProvider>);
}
async function audit(label: string) {
  const r = await axe.run(document.body, { runOnly: { type: "tag", values: ["wcag2a", "wcag2aa", "wcag21a", "wcag21aa", "best-practice"] }, rules: { "color-contrast": { enabled: false }, region: { enabled: false } } });
  const bad = r.violations.map((v) => `${label}: [${v.impact}] ${v.id}: ${v.help} -> ${v.nodes.slice(0, 2).map((n) => n.target.join(" ")).join(" | ")}`);
  expect(bad).toEqual([]);
}

describe("accessibility (axe-core)", () => {
  it("public pages", async () => {
    token.clear();
    app("/welcome"); await screen.findByText(/Catch child under-nutrition earlier/); await audit("landing");
    cleanup(); app("/login"); await screen.findByText(/Health staff sign in/); await audit("login");
    cleanup(); app("/parent"); await screen.findAllByText(/Parent sign in/); await audit("parent login");
  });
  it("portal pages as the read-only guest", async () => {
    const g = await api<any>("/auth/guest", { method: "POST", auth: false }); token.set(g.access_token);
    app("/"); await screen.findByText("Screenings today"); await screen.findAllByText(/Moderate|Severe|Trend/); await audit("dashboard");
    cleanup(); app("/alerts"); await screen.findAllByText(/Moderate|Severe|Trend/, {}, { timeout: 5000 }); await audit("alerts");
    cleanup(); app("/children"); await screen.findAllByText(/\*{3,}/, {}, { timeout: 5000 }); await audit("children");
    cleanup(); app("/devices"); await screen.findAllByText("SIM01", {}, { timeout: 5000 }); await audit("devices");
    cleanup(); app("/qa"); await screen.findByText(/Flagged records/, {}, { timeout: 5000 }); await audit("device qa");
    const list = await api<any>("/children?status=sam&lim=1");
    cleanup(); app(`/children/${list.items[0].id}`); await screen.findByText("Visit history", {}, { timeout: 8000 }); await audit("child profile");
    token.clear();
  });
  it("parent home", async () => {
    const info = await api<any>("/public/info", { auth: false });
    const o = await api<any>("/parent/otp", { method: "POST", auth: false, body: { bcn: info.parent_demo.bcn, dob: info.parent_demo.dob } });
    const v = await api<any>("/parent/verify", { method: "POST", auth: false, body: { bcn: info.parent_demo.bcn, dob: info.parent_demo.dob, code: o.dev_code } });
    token.set(v.access_token);
    app("/parent/home"); await screen.findAllByText(/On track|Needs attention|No check yet/, {}, { timeout: 8000 }); await audit("parent home");
    token.clear();
  });
});
