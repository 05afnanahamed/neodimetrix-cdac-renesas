// Smoke test: renders every page against a RUNNING backend (seeded ARIES or RA6E2 instance) and fails on runtime errors.
//   (backend) uvicorn app.main:app --port 8000     (web) npm run test:smoke
import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { MemoryRouter } from "react-router-dom";
import React from "react";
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
const errs: any[] = [];
vi.spyOn(console, "error").mockImplementation((...a) => { errs.push(a); });

describe("portal smoke", () => {
  it("visitors land on the public page, then the staff login page", async () => {
    token.clear(); app("/"); await screen.findByText(/Catch child under-nutrition earlier/); await screen.findAllByText(/Open the live demo/);
    cleanup(); app("/login"); await screen.findByText(/Health staff sign in/);
  });
  it("one click opens a read-only demo with no password", async () => {
    token.clear(); app("/welcome");
    fireEvent.click((await screen.findAllByText(/Open the live demo/))[0]);
    await screen.findByText("Screenings today", {}, { timeout: 8000 });
    await screen.findByText(/Read-only demo with synthetic data/);
    expect(screen.queryByText(/Pre-register child/)).toBeNull();                 // no write controls for guests
    await waitFor(() => expect(screen.getAllByText(/Moderate|Severe|Trend/).length).toBeGreaterThan(0), { timeout: 5000 });
    expect(screen.queryAllByText("Acknowledge").length).toBe(0);
    cleanup(); app("/children"); await screen.findByRole("heading", { name: "Children", level: 1 });
    expect(screen.queryByText(/Pre-register child/)).toBeNull();
    const list = await api<any>("/children?lim=1"); cleanup(); app(`/children/${list.items[0].id}`);
    await screen.findByText("Visit history", {}, { timeout: 8000 });
    expect(screen.queryByText("Edit profile")).toBeNull(); expect(screen.queryByLabelText("New follow-up note")).toBeNull();
    token.clear();
  });
  it("staff pages render with real data", async () => {
    const r = await api<any>("/auth/login", { method: "POST", body: { email: "admin@demo.local", password: "ChangeMe!123" }, auth: false });
    token.set(r.access_token);
    app("/"); await screen.findByText("Screenings today"); await screen.findByText("Alerts inbox");
    await waitFor(() => expect(screen.getAllByText(/SAM|MAM|Trend/).length).toBeGreaterThan(0), { timeout: 5000 });
    cleanup(); app("/children"); await screen.findByRole("heading", { name: "Children", level: 1 }); await waitFor(() => expect(screen.getAllByText(/\*+SYN|\*+\d{4}|\*+[0-9A-Z]{4}/).length).toBeGreaterThan(3), { timeout: 5000 });
    cleanup(); app("/alerts"); await screen.findByRole("heading", { name: "Alerts", level: 1 }); await screen.findAllByText("Acknowledge", {}, { timeout: 5000 });
    cleanup(); app("/devices"); await screen.findByText(/Register device/); await screen.findAllByText("SIM01", {}, { timeout: 5000 });
    cleanup(); app("/qa"); await screen.findByRole("heading", { name: "Device QA", level: 1 }); await screen.findByText(/Flagged records/, {}, { timeout: 5000 });
    cleanup(); app("/audit"); await screen.findByRole("heading", { name: "Audit log", level: 1 }); await screen.findAllByText(/login/, {}, { timeout: 5000 });
  });
  it("child profile with the three charts", async () => {
    const r = await api<any>("/auth/login", { method: "POST", body: { email: "doctor@demo.local", password: "ChangeMe!123" }, auth: false });
    token.set(r.access_token);
    const list = await api<any>("/children?status=sam&lim=1");
    const id = list.items[0].id;
    app(`/children/${id}`);
    await screen.findByText("Visit history", {}, { timeout: 8000 });
    await screen.findByText("Weight-for-length", { selector: "span" }, { timeout: 8000 }).catch(() => screen.findAllByText(/Weight-for-length/));
    expect(document.querySelectorAll(".recharts-line").length).toBeGreaterThan(5);        // 7 SD curves + child
    expect(screen.getAllByText("PDF report").length).toBe(1);
  });
  it("parent view in Tamil", async () => {
    token.clear(); localStorage.setItem("ndm_lang", "ta"); app("/parent");
    await screen.findByText("பெற்றோர் உள்நுழைவு"); localStorage.setItem("ndm_lang", "en");
  });
  it("no React runtime errors", () => { const bad = errs.filter((a) => String(a[0]).match(/Warning|Error|Uncaught/) && !String(a[0]).includes("act(")); expect(bad).toEqual([]); });
});
