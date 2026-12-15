#!/usr/bin/env python3
"""Neo Dimetrix device simulator (stdlib only, except openpyxl for ra6e2 z-score).
Speaks raw HTTP/1.1 with Content-Length + Connection: close, like an AT-command Wi-Fi stack.

  python device_simulator.py --profile aries_v3 --token <TOKEN> --dev ARIES01 online
  python device_simulator.py --profile ra6e2 --token <TOKEN> --dev RA6E201 offline-flush
  scenarios: online | offline-flush | duplicates | bad-token | malformed | all

Profiles: aries_v3 = no on-device z (z=-32768), fetches compact CSV history before each visit;
          ra6e2   = computes z on-device (simulated from the WHO table with +/-0.02 noise).
Each scenario prints PASS/FAIL against the expected server behaviour; exit code 1 on any FAIL."""
import argparse, hashlib, hmac, http.client, json, random, sys, time
from pathlib import Path
from urllib.parse import urlparse

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "backend"))
rnd = random.Random()
RES = []


def check(name, ok, info=""):
    RES.append(ok)
    print(("PASS  " if ok else "FAIL  ") + name + (f"  [{info}]" if info else ""))


class Dev:
    def __init__(self, a):
        u = urlparse(a.url)
        self.host, self.port, self.tls = u.hostname, u.port or (443 if u.scheme == "https" else 80), u.scheme == "https"
        self.a, self.profile = a, a.profile
        self.state_f = Path(f"sim_state_{a.dev}.json")
        self.seq = json.loads(self.state_f.read_text())["seq"] if self.state_f.exists() else int(time.time()) % 10_000_000
        self.lut = self._lut() if a.profile == "ra6e2" else None

    def _lut(self):
        try:
            import openpyxl
            from app.clinical import lms
        except Exception:
            print("(ra6e2 profile: openpyxl/backend not found, device z disabled)"); return None
        d = {}
        for sex, fn in ((1, "wfl_boys.xlsx"), (2, "wfl_girls.xlsx")):
            ws = openpyxl.load_workbook(Path(__file__).resolve().parent.parent / "backend/data/who" / fn, data_only=True).worksheets[0]
            rows = list(ws.iter_rows(values_only=True)); h = [str(c).lower() for c in rows[0]]
            d[sex] = {round(float(r[0]) * 10): (r[h.index("l")], r[h.index("m")], r[h.index("s")]) for r in rows[1:] if isinstance(r[0], (int, float))}
        self.lms = lms
        return d

    def next_seq(self):
        self.seq += 1
        self.state_f.write_text(json.dumps({"seq": self.seq}))  # persisted, like firmware must do
        return self.seq

    def http(self, method, path, body=None, token=None, sign=True, verbose=False):
        h = {"Host": self.host, "Connection": "close", "Authorization": f"Bearer {token or self.a.token}"}
        data = body if isinstance(body, bytes) else (json.dumps(body, separators=(",", ":")).encode() if body is not None else b"")
        if body is not None:
            h["Content-Type"] = "application/json"
        if self.a.hmac and body is not None and sign:
            h["X-Sig"] = hmac.new(self.a.hmac.encode(), data, hashlib.sha256).hexdigest()
        c = (http.client.HTTPSConnection if self.tls else http.client.HTTPConnection)(self.host, self.port, timeout=10)
        c.request(method, path, body=data or None, headers=h)
        r = c.getresponse(); txt = r.read().decode(errors="replace"); c.close()
        if verbose or self.a.verbose:
            print(f"--> {method} {path} ({len(data)} B)\n<-- {r.status} {txt[:300]}")
        return r.status, txt

    def record(self, bcn, w, l, sex=1, t=None, **o):
        z = -32768
        if self.lut and sex in (1, 2) and round(l * 1) in self.lut[sex]:
            z = int(round(self.lms.z_who(w / 1000, *self.lut[sex][l]) * 100 + rnd.uniform(-2, 2)))
        r = dict(seq=self.next_seq(), bcn=bcn, sex=sex, w=w, l=l, mode=0, bat=3700 + rnd.randint(-80, 80), z=z, fl=0,
                 t=int(time.time()) if t is None else t, tq=2, m=rnd.randint(1000, 90000), fw="sim1")
        r.update(o)
        return r

    def batch(self, recs):
        return {"dev": self.a.dev, "mn": 100000, "r": recs}


def new_bcn():
    return f"SIM{rnd.randint(10**8, 10**9 - 1)}"


def s_online(d):
    print("\n== online: 3 visits, history first (profile behaviour) ==")
    b = new_bcn()
    for i, (w, l) in enumerate([(5200, 580), (5600, 590), (5950, 600)]):
        st, txt = d.http("POST", "/api/v1/device/history?fmt=csv", {"bcn": b, "n": 4}) if d.profile == "aries_v3" else (200, "")
        st2, txt2 = d.http("POST", "/api/v1/device/records", d.batch([d.record(b, w, l, t=int(time.time()) - (3 - i) * 86400 * 21)]))
        check(f"visit {i + 1} accepted", st2 == 200 and json.loads(txt2)["r"][0]["k"] == 0, txt2[:60])
    st, txt = d.http("GET", "/api/v1/device/history/" + b + "?n=3&fmt=csv")
    check("history csv has 1 header + 3 visits", st == 200 and len(txt.strip().splitlines()) == 4, txt.replace("\n", " | "))
    st, txt = d.http("POST", "/api/v1/device/heartbeat", {"bat": 3650, "q": 0, "fw": "sim1"})
    check("heartbeat", st == 200)


def s_offline_flush(d):
    print("\n== offline-then-flush: 45 queued records, bursts of 20, one lost response ==")
    queue = []
    for i in range(45):
        b = new_bcn() if i % 5 == 0 else queue[-1][0]["bcn"]
        queue.append((d.record(b, 4000 + i * 30, 560 + i, t=0 if i % 3 == 0 else int(time.time()) - 3600 + i), i))
    queue = [q[0] for q in queue]
    sent_ok, dups, lost_once = 0, 0, True
    while queue:
        burst = queue[:20]
        st, txt = d.http("POST", "/api/v1/device/records", d.batch(burst))
        if lost_once and len(burst) == 20:
            lost_once = False
            print("   (simulating lost response: firmware keeps everything queued and retries)")
            continue
        res = json.loads(txt)["r"]
        cleared = [r for r, x in zip(burst, res) if x["k"] in (0, 1)]  # clear ONLY acked (ok/duplicate)
        sent_ok += sum(1 for x in res if x["k"] == 0)
        dups += sum(1 for x in res if x["k"] == 1)
        for r in cleared:
            queue.remove(r)
        if any(x["k"] == 2 for x in res):
            print("   rejected:", [x for x in res if x["k"] == 2]); break
    check("queue fully drained only via acks", not queue)
    check("lost-response retry gave 20 duplicates + 25 new (no double insert)", (dups, sent_ok) == (20, 25), f"dup={dups} new={sent_ok}")


def s_duplicates(d):
    print("\n== duplicates & conflict ==")
    b = new_bcn(); r = d.record(b, 6000, 600)
    d.http("POST", "/api/v1/device/records", d.batch([r]))
    st, txt = d.http("POST", "/api/v1/device/records", d.batch([r]))
    check("same record again -> duplicate (k=1)", json.loads(txt)["r"][0]["k"] == 1)
    r2 = dict(r, w=6100)
    st, txt = d.http("POST", "/api/v1/device/records", d.batch([r2]))
    x = json.loads(txt)["r"][0]
    check("same seq, different payload -> rejected conflict (k=2,c=4)", x["k"] == 2 and x.get("c") == 4)


def s_bad_token(d):
    print("\n== bad token ==")
    st, txt = d.http("POST", "/api/v1/device/records", d.batch([d.record(new_bcn(), 6000, 600)]), token="ndm_wrong")
    check("401 and no data", st == 401, txt)


def s_malformed(d):
    print("\n== malformed ==")
    st, _ = d.http("POST", "/api/v1/device/records", b"{not json", sign=False); check("bad JSON -> 400", st == 400)
    st, _ = d.http("POST", "/api/v1/device/records", d.batch([d.record(new_bcn(), 6000, 600) for _ in range(21)])); check("21 records -> 413", st == 413)
    bad = [dict(d.record(new_bcn(), 6000, 600), w=10), d.record("ab", 6000, 600), dict(d.record(new_bcn(), 6000, 600), w="6000"), dict(d.record(new_bcn(), 6000, 600), l=6000)]
    st, txt = d.http("POST", "/api/v1/device/records", d.batch(bad))
    codes = [(x["k"], x.get("c")) for x in json.loads(txt)["r"]]
    check("bad records rejected with reasons (range, bcn, schema, range)", codes == [(2, 2), (2, 5), (2, 1), (2, 2)], str(codes))
    st, _ = d.http("POST", "/api/v1/device/records", {"dev": "WRONG", "r": [d.record(new_bcn(), 6000, 600)]}); check("wrong dev -> 403", st == 403)


SC = {"online": s_online, "offline-flush": s_offline_flush, "duplicates": s_duplicates, "bad-token": s_bad_token, "malformed": s_malformed}

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("scenario", choices=list(SC) + ["all"])
    ap.add_argument("--profile", choices=["aries_v3", "ra6e2"], required=True)
    ap.add_argument("--url", default="http://127.0.0.1:8000"); ap.add_argument("--token", required=True)
    ap.add_argument("--dev", required=True); ap.add_argument("--hmac"); ap.add_argument("--verbose", action="store_true")
    a = ap.parse_args(); d = Dev(a)
    for n in (SC if a.scenario == "all" else [a.scenario]):
        SC[n](d)
    print(f"\n{sum(RES)}/{len(RES)} checks passed"); sys.exit(0 if all(RES) else 1)
