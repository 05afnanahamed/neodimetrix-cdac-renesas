import * as Tabs from "@radix-ui/react-tabs";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { BellOff } from "lucide-react";
import { useState } from "react";
import { Link } from "react-router-dom";
import { api } from "../lib/api";
import { ago, z2 } from "../lib/format";
import { useAuth } from "../lib/auth";
import { Button, Card, EmptyState, Field, Modal, PageTitle, Skeleton, StatusBadge, useToast } from "../components/ui";
import { AlertRow } from "./Dashboard";

function List({ status }: { status: string }) {
  const { readOnly } = useAuth();
  const q = useQuery({ queryKey: ["alerts", status], queryFn: () => api<any[]>(`/alerts?status=${status}`) });
  const qc = useQueryClient(); const toast = useToast();
  const [res, setRes] = useState<any>(null); const [note, setNote] = useState("");
  const resolve = useMutation({
    mutationFn: () => api(`/alerts/${res.id}`, { method: "PATCH", body: { status: "resolved", notes: note } }),
    onSuccess: () => { toast("Alert resolved"); setRes(null); setNote(""); qc.invalidateQueries({ queryKey: ["alerts"] }); qc.invalidateQueries({ queryKey: ["kpis"] }); },
    onError: () => toast("Could not resolve the alert", "err"),
  });
  if (q.isLoading) return <div className="grid gap-2"><Skeleton className="h-12" /><Skeleton className="h-12" /></div>;
  if (!q.data?.length) return <EmptyState icon={<BellOff size={32} />} title={`No ${status} alerts`} text="Nothing here right now." action={<Link to="/children"><Button v="outline">Browse children</Button></Link>} />;
  return (
    <>
      <ul>
        {status === "open" ? q.data.map((a) => <div key={a.id} className="flex items-center gap-2"><div className="flex-1"><AlertRow a={a} /></div>{!readOnly && <Button v="ghost" onClick={() => setRes(a)}>Resolve</Button>}</div>)
          : q.data.map((a) => (
            <li key={a.id} className="flex flex-wrap items-center gap-2 border-t border-line py-2 first:border-t-0">
              <StatusBadge status={a.type === "TREND" ? "trend" : a.type.toLowerCase()} />
              <Link className="font-medium text-accent underline" to={`/children/${a.child_id}`}>{a.bcn_masked}</Link>
              <span className="text-caption text-sub">z {z2(a.last_z)} · {ago(a.created_at)}{a.notes ? ` · ${a.notes}` : ""}</span>
              {status === "acknowledged" && !readOnly && <Button v="ghost" className="ml-auto" onClick={() => setRes(a)}>Resolve</Button>}
            </li>))}
      </ul>
      <Modal open={!!res} onOpenChange={(o) => !o && setRes(null)} title="Resolve alert" description="Add a short note about the follow-up action (for example: referred to NRC, counselled caregiver).">
        <div className="grid gap-4">
          <Field label="Follow-up note"><textarea className="min-h-24 w-full rounded-md border border-line bg-surface p-2" value={note} onChange={(e) => setNote(e.target.value)} maxLength={500} /></Field>
          <div className="flex justify-end gap-2"><Button v="outline" onClick={() => setRes(null)}>Cancel</Button><Button onClick={() => resolve.mutate()} disabled={resolve.isPending}>Resolve</Button></div>
        </div>
      </Modal>
    </>
  );
}

export default function Alerts() {
  return (
    <>
      <PageTitle title="Alerts" />
      <Tabs.Root defaultValue="open">
        <Tabs.List className="mb-4 flex gap-2" aria-label="Alert status">
          {["open", "acknowledged", "resolved"].map((s) => (
            <Tabs.Trigger key={s} value={s} className="min-h-11 rounded-md px-4 font-medium capitalize text-sub data-[state=active]:bg-accent data-[state=active]:text-accent-fg hover:bg-muted data-[state=active]:hover:bg-accent">{s}</Tabs.Trigger>))}
        </Tabs.List>
        {["open", "acknowledged", "resolved"].map((s) => <Tabs.Content key={s} value={s}><Card><List status={s} /></Card></Tabs.Content>)}
      </Tabs.Root>
    </>
  );
}
