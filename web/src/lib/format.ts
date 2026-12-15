export const fmtDate = (t?: number | null) => (t ? new Date(t * 1000).toLocaleDateString(undefined, { day: "2-digit", month: "short", year: "numeric" }) : "-");
export const fmtDateTime = (t?: number | null) => (t ? new Date(t * 1000).toLocaleString(undefined, { day: "2-digit", month: "short", hour: "2-digit", minute: "2-digit" }) : "-");
export function ago(t?: number | null): string {
  if (!t) return "never";
  const s = Math.max(0, Math.floor(Date.now() / 1000 - t));
  if (s < 60) return "just now";
  if (s < 3600) return `${Math.floor(s / 60)} min ago`;
  if (s < 86400) return `${Math.floor(s / 3600)} h ago`;
  return `${Math.floor(s / 86400)} d ago`;
}
export const kg = (g?: number | null) => (g == null ? "-" : (g / 1000).toFixed(2));
export const z2 = (z?: number | null) => (z == null ? "-" : (z > 0 ? "+" : "") + z.toFixed(2));
export const lagText = (s?: number | null) => (s == null ? "-" : s < 90 ? `${s} s` : s < 5400 ? `${Math.round(s / 60)} min` : s < 172800 ? `${(s / 3600).toFixed(1)} h` : `${Math.round(s / 86400)} d`);
export const sexText = (s: number) => (s === 1 ? "Male" : s === 2 ? "Female" : "Unknown");
export const NOTICE = "Screening aid, not a diagnosis.";
