import { createContext, useContext, useEffect, useState, ReactNode } from "react";
import { useQueryClient } from "@tanstack/react-query";
import { api, token } from "./api";

export type Me = { id: number; email: string; role: string; locale: string; instance: string; profile: string; notice: string };
type Ctx = { me: Me | null; loading: boolean; readOnly: boolean; guest: () => Promise<void>; login: (e: string, p: string) => Promise<void>; setSession: (t: string) => Promise<void>; logout: () => void };
const AuthCtx = createContext<Ctx>(null as any);
export const useAuth = () => useContext(AuthCtx);

export function AuthProvider({ children }: { children: ReactNode }) {
  const [me, setMe] = useState<Me | null>(null);
  const [loading, setLoading] = useState(!!token.get());
  const qc = useQueryClient();
  const load = async () => {
    try { setMe(await api<Me>("/me")); } catch { token.clear(); setMe(null); } finally { setLoading(false); }
  };
  useEffect(() => { if (token.get()) load(); }, []);
  useEffect(() => {
    const h = () => { setMe(null); qc.clear(); };
    window.addEventListener("ndm-logout", h);
    return () => window.removeEventListener("ndm-logout", h);
  }, [qc]);
  const setSession = async (t: string) => { token.set(t); setLoading(true); await load(); };
  const login = async (email: string, password: string) => {
    const r = await api<{ access_token: string }>("/auth/login", { method: "POST", body: { email, password }, auth: false });
    await setSession(r.access_token);
  };
  const guest = async () => { const r = await api<{ access_token: string }>("/auth/guest", { method: "POST", auth: false }); await setSession(r.access_token); };
  const logout = () => { token.clear(); setMe(null); qc.clear(); };
  return <AuthCtx.Provider value={{ me, loading, readOnly: me?.role === "guest", guest, login, setSession, logout }}>{children}</AuthCtx.Provider>;
}
