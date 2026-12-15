import { useQuery } from "@tanstack/react-query";
import { api } from "../lib/api";
import { fmtDateTime } from "../lib/format";
import { EmptyState, PageTitle, Skeleton, TableWrap, td, th } from "../components/ui";

export default function Audit() {
  const q = useQuery({ queryKey: ["audit"], queryFn: () => api<any[]>("/audit?lim=200") });
  return (
    <>
      <PageTitle title="Audit log" />
      <p className="mb-4 text-sub">Who did what and when. Raw birth-certificate numbers and IP addresses are never stored here (IPs are hashed).</p>
      {q.isLoading ? <Skeleton className="h-40" /> : q.isError ? <EmptyState title="Admins only" text="The audit log is visible to administrators." /> :
        <TableWrap><table className="w-full"><thead><tr><th className={th}>Time</th><th className={th}>Actor</th><th className={th}>Action</th><th className={th}>Entity</th></tr></thead>
          <tbody>{q.data!.map((a) => <tr key={a.id}><td className={td}>{fmtDateTime(a.ts)}</td><td className={td}>{a.actor}</td><td className={td}>{a.action}</td><td className={td}>{a.entity} {a.entity_id}</td></tr>)}</tbody></table></TableWrap>}
    </>
  );
}
