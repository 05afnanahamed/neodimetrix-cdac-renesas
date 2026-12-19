import pytest
from app.main import _DIST

pytestmark = pytest.mark.skipif(not _DIST.exists(), reason="web/dist not built")


def test_link_preview_tags_use_the_real_public_address(client):
    h = {"host": "neodimetrix-aries.onrender.com", "x-forwarded-proto": "https"}
    html = client.get("/welcome", headers=h).text
    assert 'content="https://neodimetrix-aries.onrender.com/og.png"' in html
    assert 'property="og:title"' in html and "__SITE_URL__" not in html and "__TITLE__" not in html


def test_unchecked_host_header_is_never_echoed(client):
    html = client.get("/", headers={"host": 'evil"><script>alert(1)</script>'}).text
    assert "<script>alert" not in html and "__SITE_URL__" not in html


def test_assets_and_icons_are_served(client):
    for p in ("/favicon.svg", "/og.png"):
        r = client.get(p)
        assert r.status_code == 200 and len(r.content) > 200, p
    assert client.get("/og.png").headers["content-type"] == "image/png"
