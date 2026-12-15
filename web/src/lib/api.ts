const BASE = (import.meta as any).env?.VITE_API_BASE || "/api/v1";
const KEY = "ndm_token";

export const token = {
  get: () => sessionStorage.getItem(KEY),
  set: (t: string) => sessionStorage.setItem(KEY, t),
  clear: () => sessionStorage.removeItem(KEY),
};

export class ApiError extends Error {
  constructor(public status: number, message: string) { super(message); }
}

export async function api<T = any>(path: string, opts: { method?: string; body?: unknown; auth?: boolean } = {}): Promise<T> {
  const headers: Record<string, string> = {};
  if (opts.body !== undefined) headers["Content-Type"] = "application/json";
  const t = token.get();
  if (t && opts.auth !== false) headers["Authorization"] = `Bearer ${t}`;
  const r = await fetch(BASE + path, { method: opts.method || "GET", headers, body: opts.body !== undefined ? JSON.stringify(opts.body) : undefined });
  if (!r.ok) {
    let msg = r.statusText;
    try { const j = await r.json(); msg = typeof j.detail === "string" ? j.detail : JSON.stringify(j.detail ?? j); } catch { /* ignore */ }
    if (r.status === 401 && opts.auth !== false) { token.clear(); window.dispatchEvent(new Event("ndm-logout")); }
    throw new ApiError(r.status, msg);
  }
  const ct = r.headers.get("content-type") || "";
  return (ct.includes("json") ? r.json() : r.text()) as Promise<T>;
}

/** Download a file that needs the Authorization header (CSV/PDF). */
export async function download(path: string, filename: string) {
  const r = await fetch(BASE + path, { headers: { Authorization: `Bearer ${token.get()}` } });
  if (!r.ok) throw new ApiError(r.status, "download failed");
  const url = URL.createObjectURL(await r.blob());
  const a = document.createElement("a");
  a.href = url; a.download = filename; document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
