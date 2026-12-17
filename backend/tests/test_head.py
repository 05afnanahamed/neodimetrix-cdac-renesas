"""Uptime monitors (UptimeRobot, Render health checks, load balancers) often probe with HEAD, not GET."""
import pytest
from app.main import _DIST


@pytest.mark.skipif(not _DIST.exists(), reason="web/dist not built")
def test_head_and_get_on_pages(client):
    for path in ("/", "/welcome", "/login", "/parent", "/children/3"):
        h, g = client.head(path), client.get(path)
        assert h.status_code == 200 and g.status_code == 200, path
        assert h.content == b""


def test_head_on_health_and_unknown_api(client):
    assert client.head("/health").status_code == 200
    assert client.get("/health").json()["ok"] is True
    assert client.head("/api/v1/does-not-exist").status_code == 404
    assert client.post("/health").status_code == 405          # other methods are still refused
