import asyncio
from fastapi import APIRouter, Depends
from fastapi.responses import StreamingResponse
from .. import events
from ..models import User
from .staff import STAFF, need

router = APIRouter(tags=["live"])


@router.get("/events", summary="Server-sent events: 'update' whenever data changes (client falls back to polling)")
async def sse(u: User = Depends(need(*STAFF))):
    async def gen():
        last, idle = -1, 0
        yield "retry: 5000\n\n"
        while True:
            v = events.state["v"]
            if v != last:
                last, idle = v, 0
                yield f"event: update\ndata: {events.state['kind']}\n\n"
            else:
                idle += 1
                if idle % 15 == 0:
                    yield ": ping\n\n"
            await asyncio.sleep(1)
    return StreamingResponse(gen(), media_type="text/event-stream", headers={"Cache-Control": "no-store", "X-Accel-Buffering": "no"})
