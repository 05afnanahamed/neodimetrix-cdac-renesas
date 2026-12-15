import { useQuery } from "@tanstack/react-query";
import { CheckCircle2 } from "lucide-react";
import { Link } from "react-router-dom";
import { api } from "../lib/api";
import { Card, EmptyState, InfoPopover, PageTitle, Skeleton, TableWrap, td, th } from "../components/ui";

export default function DeviceQA() {
  const q = useQuery({ queryKey: ["qa"], queryFn: () => api<any>("/qa/device") });
  if (q.isLoading) return <><PageTitle title="Device QA" /><Skeleton className="h-40" /></>;
  if (q.isError) return <><PageTitle title="Device QA" /><EmptyState title="Not available" text="Device QA is visible to admins and clinicians." /></>;
  const d = q.data; const plats = Object.entries<any>(d.summary);
  return (
    <>
      <PageTitle title="Device QA" />
      <p className="mb-4 flex items-center gap-1 text-sub">Compares each device's on-board z-score with the server's WHO calculation. A record is flagged when they differ by more than {d.threshold_z} z.
        <InfoPopover label="About Device QA">Boards with an on-device z-score (for example the RA6E2 look-up table) should stay within about 0.05 z of the server. Boards that do not compute z (z = -32768) are not compared.</InfoPopover></p>
      {plats.length === 0 ? <EmptyState icon={<CheckCircle2 size={32} />} title="Nothing to compare yet" text="No record has carried a device z-score so far. Send records with a z value (RA6E2 profile) to see agreement statistics." /> :
        <div className="mb-6 grid gap-4 sm:grid-cols-2 lg:grid-cols-3">{plats.map(([p, s]) => (
          <Card key={p}><div className="text-title">{p}</div>
            <dl className="mt-2 grid grid-cols-2 gap-1"><dt className="text-sub">Compared</dt><dd>{s.n}</dd><dt className="text-sub">Mismatches</dt><dd className={s.mismatch ? "font-semibold text-danger" : ""}>{s.mismatch}</dd>
              <dt className="text-sub">Mean |Δz|</dt><dd>{s.mean_abs_dz}</dd><dt className="text-sub">Max |Δz|</dt><dd>{s.max_abs_dz}</dd></dl></Card>))}</div>}
      <h2 className="mb-2 text-title">Flagged records</h2>
      {d.mismatches.length === 0 ? <p className="text-sub">No mismatches. Device and server agree within the threshold.</p> :
        <TableWrap><table className="w-full"><thead><tr><th className={th}>Record</th><th className={th}>Device</th><th className={th}>Weight g</th><th className={th}>Length mm</th><th className={th}>Device z</th><th className={th}>Server z</th><th className={th}>Δz</th></tr></thead>
          <tbody>{d.mismatches.map((m: any) => (
            <tr key={m.measurement_id}><td className={td}>#{m.measurement_id}</td><td className={td}>{m.device} ({m.platform})</td><td className={td}>{m.w}</td><td className={td}>{m.l}</td><td className={td}>{m.z_dev.toFixed(2)}</td><td className={td}>{m.z_srv.toFixed(2)}</td>
              <td className={td + " font-semibold text-danger"}>{Math.abs(m.z_dev - m.z_srv).toFixed(2)}</td></tr>))}</tbody></table></TableWrap>}
      <p className="mt-4 text-caption text-sub">Reference data: <code>who2006-lms</code>. Firmware can validate its integer z-score offline with the test vectors from <code>tools/gen_who_lut.py</code>. <Link className="underline" to="/devices">Devices</Link></p>
    </>
  );
}
