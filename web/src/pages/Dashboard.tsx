import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { Baby, BellOff, Cpu, Plus } from "lucide-react";
import { Link } from "react-router-dom";
import { api } from "../lib/api";
import { ago, lagText, z2 } from "../lib/format";
import { useAuth } from "../lib/auth";
import { Button, Card, EmptyState, InfoPopover, PageTitle, Skeleton, StatusBadge, useToast } from "../components/ui";

const kpi = (label: string, value: any, sub?: string, tone = "text-fg", info?: string) => (
  <Card className="flex flex-col gap-1" key={label}>
    <div className="flex items-center justify-between text-caption font-medium text-sub">{label}{info && <InfoPopover label={`About ${label}`}>{info}</InfoPopover>}</div>
    <div className={`text-display ${tone}`}>{value}</div>
    {sub && <div className="text-caption text-sub">{sub}</div>}
  </Card>
);

export function AlertRow({ a }: { a: any }) {
  const qc = useQueryClient(); const toast = useToast(); const { readOnly } = useAuth();
  const ack = useMutation({
    mutationFn: () => api(`/alerts/${a.id}`, { method: "PATCH", body: { status: "acknowledged" } }),
    onMutate: async () => {                                  // optimistic: remove from the open list instantly
      await qc.cancelQueries({ queryKey: ["alerts"] });
      const prev = qc.getQueriesData<any[]>({ queryKey: ["alerts", "open"] });
      qc.setQueriesData<any[]>({ queryKey: ["alerts", "open"] }, (old) => old?.filter((x) => x.id !== a.id));
      return { prev };
    },
    onError: (_e, _v, ctx) => { ctx?.prev.forEach(([k, d]) => qc.setQueryData(k, d)); toast("Could not acknowledge the alert", "err"); },
    onSuccess: () => toast("Alert acknowledged"),
    onSettled: () => { qc.invalidateQueries({ queryKey: ["alerts"] }); qc.invalidateQueries({ queryKey: ["kpis"] }); },
  });
  const badge = a.type === "TREND" ? "trend" : a.type.toLowerCase();
  return (
    <li className="flex flex-wrap items-center gap-2 border-t border-line py-2 first:border-t-0">
      <StatusBadge status={badge} />
      <Link className="font-medium text-accent underline" to={`/children/${a.child_id}`}>{a.bcn_masked}</Link>
      <span className="text-caption text-sub">z {z2(a.last_z)} · {a.last_w ? (a.last_w / 1000).toFixed(2) + " kg" : ""} · {ago(a.created_at)}</span>
      {a.status === "open" && !readOnly && <Button v="outline" className="ml-auto" onClick={() => ack.mutate()}>Acknowledge</Button>}
    </li>
  );
}

export default function Dashboard() {
  const { readOnly } = useAuth();
  const k = useQuery({ queryKey: ["kpis"], queryFn: () => api("/stats/kpis") });
  const al = useQuery({ queryKey: ["alerts", "open"], queryFn: () => api<any[]>("/alerts?status=open") });
  const rc = useQuery({ queryKey: ["recent"], queryFn: () => api<any[]>("/measurements/recent?lim=8") });
  const d = k.data;
  return (
    <>
      <PageTitle title="Dashboard">{!readOnly && <Link to="/children?new=1"><Button><Plus size={16} aria-hidden /> Pre-register child</Button></Link>}</PageTitle>
      <section aria-label="Key numbers" className="grid grid-cols-1 gap-4 sm:grid-cols-2 lg:grid-cols-5">
        {k.isLoading ? Array.from({ length: 5 }).map((_, i) => <Card key={i}><Skeleton className="mb-2 h-4 w-24" /><Skeleton className="h-10 w-16" /></Card>) : d && <>
          {kpi("Screenings today", d.screenings_today, `${d.children_total} children registered`)}
          {kpi("Open SAM alerts", d.open_sam, "z below -3", d.open_sam ? "text-danger" : "text-fg")}
          {kpi("Open MAM alerts", d.open_mam, "z from -3 to -2", d.open_mam ? "text-warn" : "text-fg")}
          {kpi("Devices online", `${d.devices_online}/${d.devices_total}`, "seen in the last 15 min")}
          {kpi("Sync lag", lagText(d.avg_sync_lag_s), "median, last 24 h", "text-fg", "Time between a measurement being taken on the device and reaching the server. Long values are normal for offline camps.")}
        </>}
      </section>
      <div className="mt-6 grid gap-6 lg:grid-cols-2">
        <Card>
          <div className="mb-2 flex items-center justify-between"><h2 className="text-title">Alerts inbox</h2><Link className="text-accent underline" to="/alerts">View all</Link></div>
          {al.isLoading ? <div className="grid gap-2"><Skeleton /><Skeleton /><Skeleton /></div>
            : al.data?.length ? <ul>{al.data.slice(0, 8).map((a) => <AlertRow key={a.id} a={a} />)}</ul>
            : <EmptyState icon={<BellOff size={32} />} title="No open alerts" text="When a child is flagged SAM, MAM or trending toward danger, the alert shows up here." action={<Link to="/children"><Button v="outline">Browse children</Button></Link>} />}
        </Card>
        <Card>
          <h2 className="mb-2 text-title">Recent screenings</h2>
          {rc.isLoading ? <div className="grid gap-2"><Skeleton /><Skeleton /><Skeleton /></div>
            : rc.data?.length ? <ul>{rc.data.map((m) => (
              <li key={m.id} className="flex flex-wrap items-center gap-2 border-t border-line py-2 first:border-t-0">
                <Link className="font-medium text-accent underline" to={`/children/${m.child_id}`}>{m.bcn_masked}</Link>
                <StatusBadge status={m.status} />
                <span className="text-caption text-sub">{(m.w / 1000).toFixed(2)} kg · {(m.l / 10).toFixed(1)} cm · {m.device} · {ago(m.received_at)}</span>
              </li>))}</ul>
            : <EmptyState icon={<Cpu size={32} />} title="No screenings yet" text="Register a device and send a first record from the simulator or the real board." action={<Link to="/devices"><Button>Go to Devices</Button></Link>} />}
        </Card>
      </div>
      {d && d.stub_children > 0 && (
        <Card className="mt-6 flex flex-wrap items-center gap-4">
          <Baby aria-hidden /> <span><b>{d.stub_children}</b> child record(s) were created from a device and still need sex and date of birth for accurate z-scores.</span>
          <Link to="/children?status=unknown" className="ml-auto"><Button v="outline">Review them</Button></Link>
        </Card>)}
    </>
  );
}
