#!/usr/bin/env python3
"""A "board" in Python: values, a switch, a slider and alerts.

    pip install websockets
    ENEON_TOKEN=edt_... python3 board.py [wss://your-relay]
"""
import asyncio
import json
import os
import random
import sys

import websockets

TOKEN = os.environ.get("ENEON_TOKEN") or sys.exit("set ENEON_TOKEN to the device token")
SERVER = sys.argv[1] if len(sys.argv) > 1 else "wss://tunnels.eneontechnologies.com"

state = {"lamp": False, "level": 40}
WIDGETS = [
    {"key": "temp", "type": "gauge", "label": "Temperature", "unit": "°C", "min": 0, "max": 50},
    {"key": "lamp", "type": "switch", "label": "Lamp"},
    {"key": "level", "type": "slider", "label": "Level", "unit": "%", "min": 0, "max": 100},
]


def run(key, value):
    """Does what a control asks. Raise ValueError to say why it did not work."""
    if key == "lamp":
        state["lamp"] = bool(value)
    elif key == "level":
        if not 0 <= float(value) <= 100:
            raise ValueError("the level goes from 0 to 100")
        state["level"] = float(value)
    else:
        raise ValueError("this program has nothing for " + key)


async def send(ws, **message):
    await ws.send(json.dumps(message))


async def measure(ws):
    while True:
        await send(ws, type="data", values={"temp": round(22 + random.random(), 1)})
        await asyncio.sleep(5)


async def session():
    headers = {"Authorization": "Bearer " + TOKEN}
    # The name of this setting changed in version 14 of the package.
    name = "additional_headers" if int(websockets.__version__.split(".")[0]) >= 14 else "extra_headers"
    async with websockets.connect(SERVER + "/_eneon/ws/iot", **{name: headers}) as ws:
        print("connected")
        await send(ws, type="hello", board="Python", firmware="1.0", ping=True, widgets=WIDGETS)
        await send(ws, type="data", values=state)
        task = asyncio.create_task(measure(ws))
        try:
            async for raw in ws:
                m = json.loads(raw)
                if m["type"] == "command":
                    try:
                        run(m["key"], m["value"])
                        await send(ws, type="result", id=m["id"], ok=True)
                    except (ValueError, TypeError) as e:
                        await send(ws, type="result", id=m["id"], ok=False, text=str(e))
                    await send(ws, type="data", values=state)
                elif m["type"] == "ping":  # is this program still there?
                    await send(ws, type="pong")
                elif m["type"] == "error":
                    print("the relay says:", m["text"])
        finally:
            task.cancel()


async def main():
    wait = 2
    while True:
        try:
            await session()
            wait = 2
        except (OSError, websockets.WebSocketException) as e:
            print("not connected:", e)
        await asyncio.sleep(wait)
        wait = min(60, wait * 2)


try:
    asyncio.run(main())
except KeyboardInterrupt:
    pass
