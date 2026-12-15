"""Tiny in-process change bus for SSE. Single-process only; the portal also polls as a fallback."""
import time

state = {"v": 0, "at": 0, "kind": ""}


def bump(kind: str = "update"):
    state["v"] += 1
    state["at"] = int(time.time())
    state["kind"] = kind
