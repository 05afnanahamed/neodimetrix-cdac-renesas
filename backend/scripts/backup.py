"""Database backup. SQLite: consistent online copy. PostgreSQL: pg_dump (must be installed).
  python -m scripts.backup            (uses NDM_ENV_FILE / NDM_DATABASE_URL like the app)
Backups land in backend/backups/. They contain infant health data: store them encrypted and off the server."""
import shutil, sqlite3, subprocess, sys, time
from pathlib import Path
from urllib.parse import urlparse
from app.config import settings

OUT = Path(__file__).resolve().parent.parent / "backups"
OUT.mkdir(exist_ok=True)
ts = time.strftime("%Y%m%d_%H%M%S")
url = settings.database_url
if url.startswith("sqlite"):
    src = Path(url.replace("sqlite:///", "", 1))
    dst = OUT / f"{settings.project_profile}_{ts}.db"
    a, b = sqlite3.connect(src), sqlite3.connect(dst)
    a.backup(b); b.close(); a.close()
else:
    if not shutil.which("pg_dump"):
        sys.exit("pg_dump not found: install the PostgreSQL client tools")
    u = urlparse(url.replace("+psycopg", ""))
    dst = OUT / f"{settings.project_profile}_{ts}.sql"
    env = {"PGPASSWORD": u.password or ""}
    subprocess.run(["pg_dump", "-h", u.hostname or "localhost", "-p", str(u.port or 5432), "-U", u.username or "", "-d", u.path.lstrip("/"), "-f", str(dst)],
                   check=True, env={**__import__("os").environ, **env})
print("backup written:", dst, f"({dst.stat().st_size // 1024} KB)")
# keep the 14 newest
for old in sorted(OUT.glob(f"{settings.project_profile}_*"))[:-14]:
    old.unlink()
