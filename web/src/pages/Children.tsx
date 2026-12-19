import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { Download, Plus, Search, TrendingDown, Users } from "lucide-react";
import { useState } from "react";
import { Link, useNavigate, useSearchParams } from "react-router-dom";
import { api, download } from "../lib/api";
import { useAuth } from "../lib/auth";
import { fmtDate, kg, sexText, z2 } from "../lib/format";
import { Button, Card, EmptyState, Field, Input, Modal, PageTitle, Select, Skeleton, StatusBadge, TableWrap, td, th, useToast } from "../components/ui";

export function ChildForm({ initial, onDone, mode }: { initial?: any; onDone: (r: any) => void; mode: "create" | "edit" }) {
  const toast = useToast();
  const [f, setF] = useState({ bcn: "", sex: String(initial?.sex || ""), dob: initial?.dob || "", ga: initial?.gestational_age_weeks ? String(initial.gestational_age_weeks) : "",
    guardian_name: initial?.guardian_name || "", guardian_contact: initial?.guardian_contact || "", consent: !!initial?.consent });
  const [err, setErr] = useState("");
  const m = useMutation({
    mutationFn: () => {
      const body: any = { sex: f.sex ? Number(f.sex) : undefined, dob: f.dob || undefined, gestational_age_weeks: f.ga ? Number(f.ga) : undefined,
        guardian_name: f.guardian_name, guardian_contact: f.guardian_contact, consent: f.consent };
      return mode === "create" ? api("/children", { method: "POST", body: { ...body, bcn: f.bcn } }) : api(`/children/${initial.id}`, { method: "PATCH", body });
    },
    onSuccess: (r) => { toast(mode === "create" ? "Child registered" : r.recomputed ? `Saved. ${r.recomputed} past visit(s) re-scored.` : "Saved"); onDone(r); },
    onError: (e: any) => setErr(e.message),
  });
  const set = (k: string) => (e: any) => setF({ ...f, [k]: e.target.type === "checkbox" ? e.target.checked : e.target.value });
  return (
    <form onSubmit={(e) => { e.preventDefault(); setErr(""); m.mutate(); }} className="grid gap-4">
      {mode === "create" && <Field label="Birth certificate number" hint="6-20 characters: letters, digits, - or /"><Input required value={f.bcn} onChange={set("bcn")} /></Field>}
      <div className="grid gap-4 sm:grid-cols-2">
        <Field label="Sex" hint="Needed for WHO z-scores"><Select required value={f.sex} onChange={set("sex")}><option value="">Select</option><option value="1">Male</option><option value="2">Female</option></Select></Field>
        <Field label="Date of birth"><Input type="date" value={f.dob} onChange={set("dob")} max={new Date().toISOString().slice(0, 10)} /></Field>
        <Field label="Gestational age (weeks)" hint="Optional. Below 37 uses corrected age"><Input type="number" min={22} max={44} value={f.ga} onChange={set("ga")} /></Field>
        <Field label="Guardian name"><Input value={f.guardian_name} onChange={set("guardian_name")} /></Field>
      </div>
      <Field label="Guardian contact"><Input value={f.guardian_contact} onChange={set("guardian_contact")} inputMode="tel" /></Field>
      <label className="flex min-h-11 items-center gap-2"><input type="checkbox" className="h-5 w-5" checked={f.consent} onChange={set("consent")} /> Guardian has given consent to store this child's data and to parent access</label>
      {err && <div role="alert" className="rounded-md border border-danger/40 bg-danger/10 p-2 text-danger">{err}</div>}
      <div className="flex justify-end"><Button type="submit" disabled={m.isPending}>{m.isPending ? "Saving..." : "Save"}</Button></div>
    </form>
  );
}

export default function Children() {
  const [sp, setSp] = useSearchParams(); const nav = useNavigate(); const { me } = useAuth(); const toast = useToast(); const qc = useQueryClient();
  const [q, setQ] = useState(sp.get("q") || ""); const [status, setStatus] = useState(sp.get("status") || "");
  const [sort, setSort] = useState("recent"); const [trend, setTrend] = useState(false); const [page, setPage] = useState(0);
  const lim = 25;
  const url = `/children?lim=${lim}&off=${page * lim}&sort=${sort}${q ? `&q=${encodeURIComponent(q)}` : ""}${status ? `&status=${status}` : ""}${trend ? "&trend=true" : ""}`;
  const data = useQuery({ queryKey: ["children", url], queryFn: () => api<any>(url), placeholderData: (p) => p });
  const creating = sp.get("new") === "1";
  const closeNew = () => { sp.delete("new"); setSp(sp); };
  const canExport = me?.role === "admin" || me?.role === "clinician";
  const readOnly = me?.role === "guest";
  return (
    <>
      <PageTitle title="Children">
        {canExport && <Button v="outline" onClick={() => download("/export/children.csv", "children.csv").catch(() => toast("Export failed", "err"))}><Download size={16} aria-hidden /> Export CSV</Button>}
        {!readOnly && <Button onClick={() => { sp.set("new", "1"); setSp(sp); }}><Plus size={16} aria-hidden /> Pre-register child</Button>}
      </PageTitle>
      <Card className="mb-4 grid gap-4 md:grid-cols-[1fr_auto_auto_auto]">
        <div className="relative"><Search size={16} className="absolute left-4 top-1/2 -translate-y-1/2 text-sub" aria-hidden />
          <Input className="pl-10" aria-label="Search by last 4 characters of birth certificate number or guardian name" placeholder="Search last 4 of BCN or guardian name" value={q} onChange={(e) => { setQ(e.target.value); setPage(0); }} /></div>
        <Select aria-label="Filter by status" value={status} onChange={(e) => { setStatus(e.target.value); setPage(0); }}>
          <option value="">All statuses</option><option value="sam">SAM</option><option value="mam">MAM</option><option value="normal">Normal</option><option value="unknown">Needs sex / DOB</option></Select>
        <Select aria-label="Sort" value={sort} onChange={(e) => setSort(e.target.value)}><option value="recent">Most recent visit</option><option value="z">Lowest z first</option><option value="id">Registration order</option></Select>
        <label className="flex min-h-11 items-center gap-2"><input type="checkbox" className="h-5 w-5" checked={trend} onChange={(e) => { setTrend(e.target.checked); setPage(0); }} /> Trend warnings only</label>
      </Card>
      {data.isLoading ? <div className="grid gap-2">{Array.from({ length: 6 }).map((_, i) => <Skeleton key={i} className="h-12" />)}</div>
        : !data.data?.items.length ? <EmptyState icon={<Users size={32} />} title="No children match" text="Try clearing the filters, or pre-register a child so the device roster knows their sex and date of birth."
          action={readOnly ? undefined : <Button onClick={() => { sp.set("new", "1"); setSp(sp); }}><Plus size={16} aria-hidden /> Pre-register child</Button>} />
        : <>
          <div className="hidden md:block"><TableWrap><table className="w-full text-body">
            <thead><tr><th className={th}>Child (BCN)</th><th className={th}>Sex</th><th className={th}>Last visit</th><th className={th}>Weight kg</th><th className={th}>Length cm</th><th className={th}>z</th><th className={th}>Status</th></tr></thead>
            <tbody>{data.data.items.map((c: any) => (
              <tr key={c.id} className="hover:bg-muted/60">
                <td className={td}><Link className="font-medium text-accent underline" to={`/children/${c.id}`}>{c.bcn_masked}</Link>{c.name && <span className="ml-2 text-sub">{c.name}</span>}{c.is_stub && <span className="ml-2 text-caption text-sub">(stub)</span>}</td>
                <td className={td}>{sexText(c.sex)}</td><td className={td}>{fmtDate(c.last_measured_at)}</td><td className={td}>{kg(c.last_w)}</td>
                <td className={td}>{c.last_l ? (c.last_l / 10).toFixed(1) : "-"}</td><td className={td}>{z2(c.last_z)}</td>
                <td className={td}><span className="inline-flex items-center gap-2"><StatusBadge status={c.status} />{c.trend ? <StatusBadge status="trend" /> : c.watch ? <StatusBadge status="watch" /> : null}</span></td>
              </tr>))}</tbody></table></TableWrap></div>
          <ul className="grid gap-2 md:hidden">{data.data.items.map((c: any) => (
            <li key={c.id}><Link to={`/children/${c.id}`} className="block rounded-lg border border-line bg-surface p-4">
              <div className="flex items-center justify-between"><b>{c.bcn_masked}</b>{c.name && <span className="ml-2 text-sub">{c.name}</span>}<span className="ml-auto text-caption text-sub">{fmtDate(c.last_measured_at)}</span></div>
              <div className="mt-1 text-caption text-sub">{sexText(c.sex)} · {kg(c.last_w)} kg · z {z2(c.last_z)}</div>
              <div className="mt-2 flex flex-wrap gap-2"><StatusBadge status={c.status} />{c.trend ? <StatusBadge status="trend" /> : c.watch ? <StatusBadge status="watch" /> : null}</div></Link></li>))}</ul>
          <div className="mt-4 flex items-center justify-between text-sub">
            <span>{data.data.total} children</span>
            <span className="flex items-center gap-2"><Button v="outline" disabled={page === 0} onClick={() => setPage(page - 1)}>Previous</Button><span>Page {page + 1}</span>
              <Button v="outline" disabled={(page + 1) * lim >= data.data.total} onClick={() => setPage(page + 1)}>Next</Button></span>
          </div></>}
      <Modal open={creating} onOpenChange={(o) => !o && closeNew()} title="Pre-register a child" description="So the device roster and the WHO z-score have sex and date of birth before the first visit.">
        <ChildForm mode="create" onDone={(r) => { closeNew(); qc.invalidateQueries({ queryKey: ["children"] }); nav(`/children/${r.id}`); }} />
      </Modal>
    </>
  );
}
