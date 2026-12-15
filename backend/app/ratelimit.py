import time
from collections import defaultdict, deque


class Limiter:
    def __init__(self):
        self.hits = defaultdict(deque)

    def allow(self, key: str, limit: int, window: float = 60.0) -> bool:
        now = time.monotonic()
        dq = self.hits[key]
        while dq and dq[0] <= now - window:
            dq.popleft()
        if len(dq) >= limit:
            return False
        dq.append(now)
        return True

    def reset(self):
        self.hits.clear()


limiter = Limiter()
