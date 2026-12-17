from pathlib import Path
from fastapi import FastAPI, Request
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse, JSONResponse, PlainTextResponse
from fastapi.staticfiles import StaticFiles
from .api import device, export, live, parent, staff
from .config import settings
from .models import now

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
if _DIST.exists():
    if (_DIST / "assets").exists():
        app.mount("/assets", StaticFiles(directory=_DIST / "assets"), name="assets")

    @app.api_route("/{path:path}", methods=["GET", "HEAD"], include_in_schema=False)
    def spa(path: str):
        if path.startswith(("api/", "docs", "openapi", "redoc", "health")):
            return JSONResponse({"detail": "Not Found"}, status_code=404)
        f = (_DIST / path).resolve()
        if path and f.is_file() and _DIST in f.parents:
            return FileResponse(f)
        return FileResponse(_DIST / "index.html")
