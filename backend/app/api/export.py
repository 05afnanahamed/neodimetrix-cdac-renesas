import csv, io
from datetime import datetime, timezone
from fastapi import APIRouter, Depends, HTTPException
from fastapi.responses import Response
from sqlalchemy import select
from sqlalchemy.orm import Session
from ..clinical import who
from ..db import get_session
from ..models import Child, Measurement, User
from ..security import decrypt, mask_bcn
from .staff import NOTICE, STAFF, VIEW, audit, need

router = APIRouter(tags=["export"])


def _ts(t):
    return datetime.fromtimestamp(t, timezone.utc).strftime("%Y-%m-%d %H:%M")


def _bcn(c, u):
    b = decrypt(c.bcn_enc)
    return b if u.role in ("admin", "clinician") else mask_bcn(b)  # field workers get masked BCNs in exports


def _csv(rows, name):
    buf = io.StringIO()
    w = csv.writer(buf)
    for r in rows:
        w.writerow(r)
    return Response(buf.getvalue(), media_type="text/csv; charset=utf-8",
                    headers={"Content-Disposition": f'attachment; filename="{name}"'})


@router.get("/children/{cid}/export.csv")
def child_csv(cid: int, u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    c = session.get(Child, cid) or (_ for _ in ()).throw(HTTPException(404))
    ms = session.scalars(select(Measurement).where(Measurement.child_id == cid).order_by(Measurement.measured_at_est)).all()
    audit(session, u.email, "export_child_csv", "child", cid)
    session.commit()
    rows = [["bcn", "measured_at_utc", "time_estimated", "weight_g", "length_mm", "mode", "age_days", "z_wfl_or_wfh",
             "z_wfa", "z_lhfa", "status", "trend_flags", "plausibility_flags", "device_z", "device_mismatch", "notice"]]
    for m in ms:
        f = lambda v: "" if v is None else round(v, 2)
        rows.append([_bcn(c, u), _ts(m.measured_at_est), int(m.time_estimated), m.w, m.l, "standing" if m.mode else "recumbent",
                     m.age_days if m.age_days is not None else "", f(m.z_srv), f(m.z_wfa), f(m.z_lhfa), m.status,
                     m.trend_flags, m.plaus_flags, "" if m.z_dev == -32768 else m.z_dev / 100, int(m.device_mismatch), NOTICE])
    return _csv(rows, f"child_{cid}.csv")


@router.get("/export/children.csv")
def all_csv(u: User = Depends(need("admin", "clinician")), session: Session = Depends(get_session)):
    audit(session, u.email, "export_all_csv", "children", "")
    session.commit()
    rows = [["child_id", "bcn", "sex", "dob", "last_visit_utc", "last_weight_g", "last_length_mm", "last_z", "status", "trend", "stub", "notice"]]
    for c in session.scalars(select(Child).order_by(Child.id)):
        rows.append([c.id, _bcn(c, u), {0: "", 1: "M", 2: "F"}[c.sex], c.dob or "", _ts(c.last_measured_at) if c.last_measured_at else "",
                     c.last_w or "", c.last_l or "", "" if c.last_z is None else round(c.last_z, 2), c.last_status, int(c.last_trend),
                     int(c.is_stub), NOTICE])
    return _csv(rows, "children.csv")


@router.get("/children/{cid}/report.pdf")
def child_pdf(cid: int, u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    from reportlab.graphics.shapes import Drawing, Line, PolyLine, String, Circle
    from reportlab.lib import colors
    from reportlab.lib.pagesizes import A4
    from reportlab.lib.styles import getSampleStyleSheet
    from reportlab.lib.units import mm
    from reportlab.platypus import Paragraph, SimpleDocTemplate, Spacer, Table, TableStyle
    c = session.get(Child, cid) or (_ for _ in ()).throw(HTTPException(404))
    ms = session.scalars(select(Measurement).where(Measurement.child_id == cid).order_by(Measurement.measured_at_est)).all()
    audit(session, u.email, "export_child_pdf", "child", cid)
    session.commit()
    st = getSampleStyleSheet()
    out = io.BytesIO()
    doc = SimpleDocTemplate(out, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=16 * mm,
                            title="Neo Dimetrix growth report")
    el = [Paragraph("Neo Dimetrix: growth screening report", st["Title"]),
          Paragraph(f"<b>{NOTICE}</b> Not a diagnosis; confirm with a clinician.", st["Normal"]), Spacer(1, 6),
          Paragraph(f"Child ID {c.id} &nbsp; BCN {_bcn(c, u)} &nbsp; Sex {'M' if c.sex == 1 else 'F' if c.sex == 2 else 'unknown'} &nbsp; "
                    f"DOB {c.dob or 'unknown'} &nbsp; Current status: <b>{c.last_status.upper()}</b>"
                    f"{' (trend warning)' if c.last_trend else ''}", st["Normal"]), Spacer(1, 8)]
    cv = who.curves(session, "wfl", c.sex) if c.sex in (1, 2) else None
    if cv:
        W, H, ox, oy = 480, 230, 40, 28
        d = Drawing(W, H + 20)
        xs = cv["x"]; x0, x1 = xs[0], xs[-1]
        ymax = max(cv["sd"]["3"]) * 1.05
        X = lambda v: ox + (v - x0) / (x1 - x0) * (W - ox - 8)
        Y = lambda v: oy + v / ymax * (H - oy - 8)
        d.add(Line(ox, oy, W - 8, oy)); d.add(Line(ox, oy, ox, H - 8))
        shades = {"-3": colors.HexColor("#b91c1c"), "-2": colors.HexColor("#b45309"), "0": colors.HexColor("#0f766e"),
                  "2": colors.HexColor("#b45309"), "3": colors.HexColor("#b91c1c")}
        for k, col in shades.items():
            d.add(PolyLine([v for p in zip([X(x) for x in xs], [Y(y) for y in cv["sd"][k]]) for v in p], strokeColor=col, strokeWidth=0.8))
            d.add(String(W - 6, Y(cv["sd"][k][-1]) - 3, f"{k} SD" if k != "0" else "median", fontSize=6, textAnchor="end"))
        pts = [(m.l / 10, m.w / 1000) for m in ms if x0 <= m.l / 10 <= x1]
        if len(pts) > 1:
            d.add(PolyLine([v for p in pts for v in (X(p[0]), Y(p[1]))], strokeColor=colors.black, strokeWidth=1))
        for p in pts:
            d.add(Circle(X(p[0]), Y(p[1]), 2.5, fillColor=colors.black))
        d.add(String(W / 2, 6, "Length (cm)", fontSize=8, textAnchor="middle"))
        d.add(String(8, H / 2, "kg", fontSize=8))
        d.add(String(ox, H + 8, "Weight-for-length with WHO -3 to +3 SD", fontSize=9))
        el += [d, Spacer(1, 8)]
    data = [["Date (UTC)", "Weight g", "Length mm", "z (WFL/WFH)", "z WFA", "z L/HFA", "Status", "Flags"]]
    for m in ms[-30:]:
        r2 = lambda v: "-" if v is None else f"{v:.2f}"
        data.append([_ts(m.measured_at_est), m.w, m.l, r2(m.z_srv), r2(m.z_wfa), r2(m.z_lhfa), m.status.upper(),
                     (m.trend_flags or "")[:22]])
    t = Table(data, repeatRows=1)
    t.setStyle(TableStyle([("FONTSIZE", (0, 0), (-1, -1), 7.5), ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#e2e8f0")),
                           ("GRID", (0, 0), (-1, -1), 0.3, colors.grey)]))
    el += [t, Spacer(1, 10), Paragraph("Z-scores from WHO Child Growth Standards LMS tables. Trend thresholds need clinical validation.", st["Italic"])]
    doc.build(el)
    return Response(out.getvalue(), media_type="application/pdf", headers={"Content-Disposition": f'attachment; filename="child_{cid}_report.pdf"'})
