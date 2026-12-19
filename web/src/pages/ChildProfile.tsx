import * as Tabs from "@radix-ui/react-tabs";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { AlertTriangle, ArrowLeft, Download, NotebookPen, Pencil } from "lucide-react";
import { useState } from "react";
import { Link, useParams } from "react-router-dom";
import { api, download } from "../lib/api";
import { useAuth } from "../lib/auth";
import { fmtDate, fmtDateTime, kg, sexText, z2 } from "../lib/format";
import { GrowthChart, Pt } from "../components/GrowthChart";
import { Button, Card, EmptyState, InfoPopover, Modal, Skeleton, StatusBadge, TableWrap, td, th, useToast } from "../components/ui";
import { ChildForm } from "./Children";

function Chart({ ind, sex, pts, xLabel, yLabel, title, unit, summary }: { ind: string; sex: number; pts: Pt[]; xLabel: string; yLabel: string; title: string; unit: string; summary: string }) {
  const c = useQuery({ queryKey: ["curves", ind, sex], queryFn: () => api<any>(`/who/curves?indicator=${ind}&sex=${sex}`), enabled: sex === 1 || sex === 2, retry: false });
  if (sex !== 1 && sex !== 2) return <EmptyState title="Sex is needed for WHO charts" text="Complete the child's profile (sex and date of birth) to see this chart." />;
  if (c.isLoading) return <Skeleton className="h-80" />;
  if (c.isError) return <EmptyState title="WHO table not loaded" text="Import the WHO table for this indicator (see docs/WHO_FILES_NEEDED.md)." />;
  if (!pts.length) return <EmptyState title="No points to plot yet" text="This chart needs date of birth and at least one measurement." />;
  return <GrowthChart curves={c.data} points={pts} xLabel={xLabel} yLabel={yLabel} title={title} unit={unit} summary={summary} />;
}

export default function ChildProfile() {
  const { id } = useParams(); const qc = useQueryClient(); const toast = useToast(); const { readOnly } = useAuth();
  const [edit, setEdit] = useState(false); const [note, setNote] = useState("");
  const q = useQuery({ queryKey: ["child", id], queryFn: () => api<any>(`/children/${id}`) });
  const notes = useQuery({ queryKey: ["notes", id], queryFn: () => api<any[]>(`/children/${id}/notes`) });
  const addNote = useMutation({
    mutationFn: (text: string) => api(`/children/${id}/notes`, { method: "POST", body: { text } }),
    onMutate: async (text) => {
      await qc.cancelQueries({ queryKey: ["notes", id] });
      const prev = qc.getQueryData<any[]>(["notes", id]);
      qc.setQueryData<any[]>(["notes", id], [{ id: -1, text, author: "you", created_at: Math.floor(Date.now() / 1000) }, ...(prev || [])]);
      setNote(""); return { prev };
    },
    onError: (_e, text, ctx) => { qc.setQueryData(["notes", id], ctx?.prev); setNote(text); toast("Note not saved", "err"); },
    onSuccess: () => toast("Note saved"),
    onSettled: () => qc.invalidateQueries({ queryKey: ["notes", id] }),
  });
  if (q.isLoading) return <div className="grid gap-4"><Skeleton className="h-10 w-64" /><Skeleton className="h-24" /><Skeleton className="h-80" /></div>;
  if (q.isError || !q.data) return <EmptyState title="Child not found" text="This record does not exist or you do not have access." action={<Link to="/children"><Button>Back to children</Button></Link>} />;
  const c = q.data; const ms: any[] = c.measurements; const last = ms[ms.length - 1]; const prev = ms[ms.length - 2];
  const vel = last && prev && last.t - prev.t >= 86400 ? ((last.w - prev.w) / ((last.t - prev.t) / 86400)).toFixed(1) : null;
  const wfl: Pt[] = ms.map((m) => ({ x: m.l / 10, y: m.w / 1000 }));
  const age = (m: any) => (m.corrected_age_days ?? m.age_days) / 30.4375;
  const wfa: Pt[] = ms.filter((m) => m.age_days != null).map((m) => ({ x: age(m), y: m.w / 1000 }));
  const lfa: Pt[] = ms.filter((m) => m.age_days != null).map((m) => ({ x: age(m), y: m.l / 10 }));
  const primary = last?.indicator === "wfh" ? "wfh" : "wfl";
  const sum = (z: number | null | undefined, name: string) => `Latest ${name} z-score ${z2(z)}`;
  return (
    <>
      <Link to="/children" className="mb-4 inline-flex min-h-11 items-center gap-1 text-accent underline"><ArrowLeft size={16} aria-hidden /> All children</Link>
      <div className="mb-6 flex flex-wrap items-start justify-between gap-4">
        <div>
          <h1 className="text-display">{c.name || c.bcn}</h1>
          {c.name && <div className="text-sub">BCN {c.bcn}</div>}
          <div className="mt-1 flex flex-wrap items-center gap-2 text-sub">
            {sexText(c.sex)} · DOB {c.dob || "unknown"}{c.gestational_age_weeks ? ` · ${c.gestational_age_weeks} wk gestation` : ""} · <StatusBadge status={c.status} />{c.trend ? <StatusBadge status="trend" /> : c.watch ? <StatusBadge status="watch" /> : null}
          </div>
        </div>
        <div className="flex flex-wrap gap-2">
          {!readOnly && <Button v="outline" onClick={() => setEdit(true)}><Pencil size={16} aria-hidden /> Edit profile</Button>}
          <Button v="outline" onClick={() => download(`/children/${id}/export.csv`, `child_${id}.csv`).catch(() => toast("Export failed", "err"))}><Download size={16} aria-hidden /> CSV</Button>
          <Button onClick={() => download(`/children/${id}/report.pdf`, `child_${id}_report.pdf`).catch(() => toast("Export failed", "err"))}><Download size={16} aria-hidden /> PDF report</Button>
        </div>
      </div>
      {c.is_stub && <Card className="mb-4 flex flex-wrap items-center gap-4 border-warn/50 bg-warn/10">
        <AlertTriangle className="text-warn" aria-hidden /><span className="flex-1">This child was created from a device record. Add <b>sex</b> and <b>date of birth</b> so WHO z-scores and age-based charts are correct.</span>
        {!readOnly && <Button onClick={() => setEdit(true)}>Complete profile</Button>}</Card>}
      <section aria-label="Latest measurement" className="mb-6 grid gap-4 sm:grid-cols-2 lg:grid-cols-4">
        {[["Weight", last ? `${kg(last.w)} kg` : "-", fmtDate(last?.t)], ["Length", last ? `${(last.l / 10).toFixed(1)} cm` : "-", last?.mode ? "standing" : "recumbent"],
          [`z (${primary === "wfh" ? "weight-for-height" : "weight-for-length"})`, z2(last?.z_srv), last?.note && last.note !== "ok" ? last.note : "WHO LMS"],
          ["Weight velocity", vel ? `${vel} g/day` : "-", "vs previous visit"]].map(([a, b, s]) => (
          <Card key={a as string}><div className="text-caption font-medium text-sub">{a}</div><div className="text-display">{b}</div><div className="text-caption text-sub">{s}</div></Card>))}
      </section>
      {last?.trend && <Card className="mb-6 border-warn/50 bg-warn/10"><b>Trend warning:</b> {last.trend.split(",").join(", ")}. <span className="text-sub">Thresholds need clinical validation.</span></Card>}
      <Card className="mb-6">
        <Tabs.Root defaultValue="wfl">
          <div className="mb-4 flex flex-wrap items-center gap-2">
          <Tabs.List className="flex flex-wrap gap-2" aria-label="Growth charts">
            {[["wfl", primary === "wfh" ? "Weight-for-height" : "Weight-for-length"], ["wfa", "Weight-for-age"], ["lfa", "Length/height-for-age"]].map(([v, l]) => (
              <Tabs.Trigger key={v} value={v} className="min-h-11 rounded-md px-4 font-medium text-sub hover:bg-muted data-[state=active]:bg-accent data-[state=active]:text-accent-fg">{l}</Tabs.Trigger>))}
          </Tabs.List>
          <InfoPopover label="About these charts">Bands are WHO Child Growth Standards from -3 to +3 SD. Dots are this child's measurements. Age charts use corrected age for babies born before 37 weeks.</InfoPopover>
          </div>
          <Tabs.Content value="wfl"><Chart ind={primary} sex={c.sex} pts={wfl} xLabel="Length (cm)" yLabel="Weight (kg)" title={primary === "wfh" ? "Weight-for-height" : "Weight-for-length"} unit="kg" summary={sum(last?.z_srv, "weight-for-length")} /></Tabs.Content>
          <Tabs.Content value="wfa"><Chart ind="wfa" sex={c.sex} pts={wfa} xLabel="Age (months)" yLabel="Weight (kg)" title="Weight-for-age" unit="kg" summary={sum(last?.z_wfa, "weight-for-age")} /></Tabs.Content>
          <Tabs.Content value="lfa"><Chart ind="lhfa" sex={c.sex} pts={lfa} xLabel="Age (months)" yLabel="Length (cm)" title="Length/height-for-age" unit="cm" summary={sum(last?.z_lhfa, "length-for-age")} /></Tabs.Content>
        </Tabs.Root>
      </Card>
      <h2 className="mb-2 text-title">Visit history</h2>
      <TableWrap><table className="w-full">
        <thead><tr><th className={th}>Date</th><th className={th}>Weight kg</th><th className={th}>Length cm</th><th className={th}>z WFL/WFH</th><th className={th}>z WFA</th><th className={th}>z L/HFA</th><th className={th}>Status</th><th className={th}>Flags</th></tr></thead>
        <tbody>{[...ms].reverse().map((m) => (
          <tr key={m.id}>
            <td className={td}>{fmtDateTime(m.t)}{m.time_estimated && <span className="ml-1 text-caption text-sub" title="Device had no clock; time reconstructed from sync">(est.)</span>}</td>
            <td className={td}>{kg(m.w)}</td><td className={td}>{(m.l / 10).toFixed(1)}</td><td className={td}>{z2(m.z_srv)}</td><td className={td}>{z2(m.z_wfa)}</td><td className={td}>{z2(m.z_lhfa)}</td>
            <td className={td}><StatusBadge status={m.status} /></td>
            <td className={td + " text-caption text-sub"}>{[m.trend, m.plaus, m.mismatch ? "DEVICE_MISMATCH" : ""].filter(Boolean).join(" ") || "-"}</td>
          </tr>))}</tbody></table></TableWrap>
      <h2 className="mb-2 mt-6 text-title">Follow-up notes</h2>
      <Card>
        {!readOnly && <form onSubmit={(e) => { e.preventDefault(); if (note.trim()) addNote.mutate(note.trim()); }} className="mb-4 flex flex-wrap gap-2">
          <input aria-label="New follow-up note" className="min-h-11 flex-1 rounded-md border border-line bg-surface px-4" placeholder="e.g. Counselled caregiver on feeding; revisit in 2 weeks" value={note} onChange={(e) => setNote(e.target.value)} maxLength={2000} />
          <Button type="submit" disabled={!note.trim()}><NotebookPen size={16} aria-hidden /> Add note</Button>
        </form>}
        {notes.data?.length ? <ul className="grid gap-2">{notes.data.map((n) => <li key={n.id} className="rounded-md bg-muted p-2"><div>{n.text}</div><div className="text-caption text-sub">{n.author} · {fmtDateTime(n.created_at)}</div></li>)}</ul>
          : <p className="text-sub">No notes yet. Add the first follow-up action above.</p>}
      </Card>
      <Modal open={edit} onOpenChange={setEdit} title="Edit profile" description="Changing sex, date of birth or gestational age re-scores all past visits.">
        <ChildForm mode="edit" initial={c} onDone={() => { setEdit(false); qc.invalidateQueries(); }} />
      </Modal>
    </>
  );
}
