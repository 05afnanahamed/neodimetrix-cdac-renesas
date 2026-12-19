import logging
import re
from html import escape
from pathlib import Path
from fastapi import FastAPI, Request
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse, HTMLResponse, JSONResponse, PlainTextResponse, Response
from fastapi.staticfiles import StaticFiles
from .api import device, export, live, parent, staff
from .config import settings
from .models import now

_TOKEN_Q = re.compile(r"([?&]token=)[^&\s\"']+")


class RedactToken(logging.Filter):
    """Never let a device token that arrived as ?token=... reach the access log."""
    def filter(self, record):
        if isinstance(record.msg, str):
            record.msg = _TOKEN_Q.sub(r"\1***", record.msg)
        if isinstance(record.args, tuple):
            record.args = tuple(_TOKEN_Q.sub(r"\1***", a) if isinstance(a, str) else a for a in record.args)
        return True


logging.getLogger("uvicorn.access").addFilter(RedactToken())

app = FastAPI(title=settings.instance_title + " API", version="1.0.0",
              description="Screening aid, not a diagnosis. Device API is /api/v1/device/*.")
app.add_middleware(CORSMiddleware, allow_origins=[o.strip() for o in settings.cors_origins.split(",") if o.strip()],
                   allow_methods=["*"], allow_headers=["*"])


@app.middleware("http")
async def security_headers(request: Request, call_next):
    resp = await call_next(request)
    p = request.url.path
    if p.startswith(("/api/v1/device", "/api/v1/time")):
        # keep device responses tiny: AT-command Wi-Fi modules have small receive buffers
        if "vary" in resp.headers:
            del resp.headers["vary"]
        return resp
    resp.headers.setdefault("X-Content-Type-Options", "nosniff")
    resp.headers.setdefault("Referrer-Policy", "no-referrer")
    if not p.startswith(("/docs", "/redoc", "/openapi")):
        resp.headers.setdefault("X-Frame-Options", "DENY")
        resp.headers.setdefault("Content-Security-Policy", "default-src 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'")
    return resp


@app.exception_handler(device.DeviceError)
async def _dev_err(_: Request, e: device.DeviceError):
    return JSONResponse({"ok": 0, "e": e.code}, status_code=e.status, headers={**device.HDR, **e.headers})


for r in (device.router, staff.router, parent.router, export.router, live.router):
    app.include_router(r, prefix="/api/v1")


@app.get("/api/v1/time", response_class=PlainTextResponse, tags=["device"], summary="Plain-text unix seconds")
def get_time():
    return PlainTextResponse(str(now()), headers=device.HDR)


@app.api_route("/health", methods=["GET", "HEAD"])
def health():
    return {"ok": True, "profile": settings.project_profile, "instance": settings.instance_title,
            "plain_http_allowed": settings.allow_plain_http, "web_ui": _DIST.exists()}


# ---- built web app (web/dist) served from the same origin ----
_DIST = (Path(__file__).resolve().parent.parent / settings.web_dist).resolve()
_HOST_OK = re.compile(r"^[A-Za-z0-9.\-]+(:[0-9]{1,5})?$")


def _index_html(request: Request) -> str:
    """index.html with the instance title and an ABSOLUTE site URL filled in, so link previews (WhatsApp, LinkedIn, ...) work."""
    html = (_DIST / "index.html").read_text(encoding="utf-8")
    host = request.headers.get("x-forwarded-host") or request.headers.get("host") or ""
    proto = request.headers.get("x-forwarded-proto") or request.url.scheme
    site = f"{proto}://{host}" if proto in ("http", "https") and _HOST_OK.match(host) else ""   # never echo an unchecked Host header
    return html.replace("__SITE_URL__", escape(site, quote=True)).replace("__TITLE__", escape(settings.instance_title, quote=True))


if _DIST.exists():
    if (_DIST / "assets").exists():
        app.mount("/assets", StaticFiles(directory=_DIST / "assets"), name="assets")

    @app.api_route("/{path:path}", methods=["GET", "HEAD"], include_in_schema=False)
    def spa(path: str, request: Request):
        if path.startswith(("api/", "docs", "openapi", "redoc", "health")):
            return JSONResponse({"detail": "Not Found"}, status_code=404)
        f = (_DIST / path).resolve()
        if path and f.is_file() and _DIST in f.parents and f.name != "index.html":
            return FileResponse(f)
        if request.method == "HEAD":
            return Response(b"", media_type="text/html; charset=utf-8")
        return HTMLResponse(_index_html(request), headers={"Cache-Control": "no-cache"})
