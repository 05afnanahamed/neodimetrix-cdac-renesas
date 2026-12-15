import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { BatteryMedium, Copy, Cpu, KeyRound, Plus, ShieldOff } from "lucide-react";
import { useState } from "react";
import { api } from "../lib/api";
import { useAuth } from "../lib/auth";
import { ago } from "../lib/format";
import { Button, Card, EmptyState, Field, Input, Modal, PageTitle, Select, Skeleton, TableWrap, td, th, useToast } from "../components/ui";

export default function Devices() {
  const { me } = useAuth(); const qc = useQueryClient(); const toast = useToast();
  const isAdmin = me?.role === "admin";
  const q = useQuery({ queryKey: ["devices"], queryFn: () => api<any[]>("/devices") });
  const [open, setOpen] = useState(false); const [code, setCode] = useState(""); const [platform, setPlatform] = useState(me?.profile || "simulator"); const [hmac, setHmac] = useState(false);
  const [secret, setSecret] = useState<any>(null); const [err, setErr] = useState(""); const [confirm, setConfirm] = useState<{ kind: string; d: any } | null>(null);
  const create = useMutation({
    mutationFn: () => api("/devices", { method: "POST", body: { dev_code: code.trim(), platform, hmac, hmac_required: false } }),
    onSuccess: (r) => { setOpen(false); setSecret(r); setCode(""); qc.invalidateQueries({ queryKey: ["devices"] }); toast("Device registered"); },
    onError: (e: any) => setErr(e.message),
  });
  const act = useMutation({
    mutationFn: ({ kind, d }: { kind: string; d: any }) => api(`/devices/${d.id}/${kind}`, { method: "POST" }),
    onSuccess: (r: any, v) => { setConfirm(null); qc.invalidateQueries({ queryKey: ["devices"] }); if (v.kind === "rotate") setSecret({ dev_code: v.d.dev_code, token: r.token }); else toast("Device revoked"); },
    onError: () => toast("Action failed", "err"),
  });
  const copy = (t: string) => navigator.clipboard?.writeText(t).then(() => toast("Copied"));
  return (
    <>
      <PageTitle title="Devices">{isAdmin && <Button onClick={() => { setErr(""); setOpen(true); }}><Plus size={16} aria-hidden /> Register device</Button>}</PageTitle>
      <p className="mb-4 text-sub">This instance accepts <b>{me?.profile}</b> boards and <b>simulator</b> devices only.</p>
      {q.isLoading ? <div className="grid gap-2"><Skeleton className="h-12" /><Skeleton className="h-12" /></div>
        : !q.data?.length ? <EmptyState icon={<Cpu size={32} />} title="No devices yet" text="Register a device to get a token that the firmware (or the simulator) uses to send records." action={isAdmin ? <Button onClick={() => setOpen(true)}><Plus size={16} aria-hidden /> Register device</Button> : undefined} />
        : <TableWrap><table className="w-full">
          <thead><tr><th className={th}>Device</th><th className={th}>Platform</th><th className={th}>Status</th><th className={th}>Last seen</th><th className={th}>Battery</th><th className={th}>Firmware</th><th className={th}>Queue</th>{isAdmin && <th className={th}>Actions</th>}</tr></thead>
          <tbody>{q.data.map((d) => (
            <tr key={d.id}>
              <td className={td + " font-medium"}>{d.dev_code}</td><td className={td}>{d.platform}</td>
              <td className={td}><span className="inline-flex items-center gap-2"><span className={`h-2 w-2 rounded-full ${d.status !== "active" ? "bg-danger" : d.online ? "bg-ok" : "bg-sub"}`} aria-hidden />{d.status !== "active" ? "Revoked" : d.online ? "Online" : "Offline"}</span></td>
              <td className={td}>{ago(d.last_seen)}</td>
              <td className={td}>{d.battery_mv ? <span className="inline-flex items-center gap-1"><BatteryMedium size={14} aria-hidden />{d.battery_mv} mV{d.battery_mv < 3400 ? " (low)" : ""}</span> : "-"}</td>
              <td className={td}>{d.firmware || "-"}</td><td className={td}>{d.queue_depth ?? "-"}</td>
              {isAdmin && <td className={td}><span className="flex gap-2"><Button v="outline" onClick={() => setConfirm({ kind: "rotate", d })}><KeyRound size={14} aria-hidden /> Rotate token</Button>
                {d.status === "active" && <Button v="outline" onClick={() => setConfirm({ kind: "revoke", d })}><ShieldOff size={14} aria-hidden /> Revoke</Button>}</span></td>}
            </tr>))}</tbody></table></TableWrap>}
      <Modal open={open} onOpenChange={setOpen} title="Register device" description="You will see the token once. Give it to the hardware team; it is stored hashed on the server.">
        <form onSubmit={(e) => { e.preventDefault(); setErr(""); create.mutate(); }} className="grid gap-4">
          <Field label="Device code" hint="Up to 24 characters, e.g. ARIES01. Sent as 'dev' in every request."><Input required maxLength={24} value={code} onChange={(e) => setCode(e.target.value)} pattern="[A-Za-z0-9_\-]+" /></Field>
          <Field label="Platform"><Select value={platform} onChange={(e) => setPlatform(e.target.value)}><option value={me?.profile}>{me?.profile}</option><option value="simulator">simulator</option></Select></Field>
          <label className="flex min-h-11 items-center gap-2"><input type="checkbox" className="h-5 w-5" checked={hmac} onChange={(e) => setHmac(e.target.checked)} /> Also create an HMAC-SHA256 secret (optional signature header)</label>
          {err && <div role="alert" className="rounded-md border border-danger/40 bg-danger/10 p-2 text-danger">{err}</div>}
          <div className="flex justify-end"><Button type="submit" disabled={create.isPending}>Register</Button></div>
        </form>
      </Modal>
      <Modal open={!!secret} onOpenChange={(o) => !o && setSecret(null)} title={`Credentials for ${secret?.dev_code}`} description="Copy these now. They cannot be shown again.">
        {["token", "hmac_secret"].filter((k) => secret?.[k]).map((k) => (
          <div key={k} className="mb-4"><div className="text-caption font-medium text-sub">{k === "token" ? "Bearer token" : "HMAC secret"}</div>
            <div className="flex gap-2"><code className="min-h-11 flex-1 break-all rounded-md bg-muted p-2">{secret[k]}</code><Button v="outline" onClick={() => copy(secret[k])} aria-label={`Copy ${k}`}><Copy size={16} /></Button></div></div>))}
        <div className="flex justify-end"><Button onClick={() => setSecret(null)}>I have saved it</Button></div>
      </Modal>
      <Modal open={!!confirm} onOpenChange={(o) => !o && setConfirm(null)} title={confirm?.kind === "revoke" ? "Revoke device?" : "Rotate token?"}
        description={confirm?.kind === "revoke" ? `${confirm?.d.dev_code} will be rejected immediately. Records still queued on its SD card will not sync.` : `${confirm?.d.dev_code} stops working with its old token until the firmware is updated.`}>
        <div className="flex justify-end gap-2"><Button v="outline" onClick={() => setConfirm(null)}>Cancel</Button><Button v="danger" onClick={() => confirm && act.mutate(confirm)}>{confirm?.kind === "revoke" ? "Revoke" : "Rotate"}</Button></div>
      </Modal>
    </>
  );
}
