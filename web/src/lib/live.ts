import { useEffect, useState } from "react";
import { useQueryClient } from "@tanstack/react-query";
import { token } from "./api";

/** Server-sent events over fetch (so the bearer token stays out of the URL). Falls back to polling when it fails. */
export function useLive(enabled: boolean) {
  const qc = useQueryClient();
  const [live, setLive] = useState(false);
  useEffect(() => {
    if (!enabled) return;
    let stop = false;
    const ctl = new AbortController();
    (async () => {
      while (!stop) {
        try {
          const r = await fetch("/api/v1/events", { headers: { Authorization: `Bearer ${token.get()}` }, signal: ctl.signal });
          if (!r.ok || !r.body) throw new Error("no stream");
          setLive(true);
          const rd = r.body.getReader(); const dec = new TextDecoder(); let buf = "";
          while (!stop) {
            const { done, value } = await rd.read();
            if (done) break;
            buf += dec.decode(value, { stream: true });
            let i: number;
            while ((i = buf.indexOf("\n\n")) >= 0) {
              const block = buf.slice(0, i); buf = buf.slice(i + 2);
              if (block.includes("event: update")) qc.invalidateQueries();
            }
          }
        } catch { /* fall through to retry */ }
        setLive(false);
        if (!stop) await new Promise((r) => setTimeout(r, 5000));
      }
    })();
    return () => { stop = true; ctl.abort(); };
  }, [enabled, qc]);
  return live;
}
