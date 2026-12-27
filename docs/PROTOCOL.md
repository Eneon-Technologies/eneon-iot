# The protocol

For anything that is not an ESP32 or ESP8266 with the library. Everything is
JSON in UTF-8. The device token from the dashboard goes in a header, never in
the address:

```
Authorization: Bearer <device token>
```

There are two ways. Use **one web request** for a board that reports now and
then, and a **WebSocket** for live values, controls that react at once, and
pictures.

## One web request

```sh
curl https://tunnels.eneontechnologies.com/_eneon/iot/data \
  -H "Authorization: Bearer $TOKEN" \
  -H "Content-Type: application/json" \
  -d '{"values": {"temperature": 21.5, "door": false, "status": "fine"}}'
```

All parts are optional:

```json
{
  "values": {"temperature": 21.5},
  "hello": {"board": "My board", "firmware": "1.0", "library": "",
            "widgets": [{"key": "temperature", "type": "gauge", "unit": "°C", "min": 0, "max": 50}]},
  "messages": [{"text": "Battery is low", "level": "warning"}]
}
```

The answer has the time (seconds since 1970) and what people pressed since the
last report. The relay forgets these commands once it has sent them:

```json
{"ok": true, "time": 1798286708,
 "commands": [{"type": "command", "id": "c1", "key": "valve", "value": true}]}
```

After running a command, send the new value with the next report. A board that
has not reported for an hour is shown as offline. At most 600 requests in ten
minutes.

## WebSocket

`wss://tunnels.eneontechnologies.com/_eneon/ws/iot`, with the same header.

**Say that you are still there.** Put `"ping": true` in your hello, and answer
each `{"type":"ping"}` with `{"type":"pong"}`. The relay sends one when it has
heard nothing for two seconds. After five seconds without any message the board
is shown as offline, until it says something again. After 35 seconds the relay
closes the connection. Without `"ping": true` the relay relies on WebSocket
pings, which every library answers. But a proxy on the way can answer them too,
and then a board that lost its power stays online for a long time.

A board has one connection: a new one replaces the old one.

### You send

**First, say what you are.** Send it again whenever the page changes.

```json
{"type": "hello", "board": "Raspberry Pi Pico W", "firmware": "1.0", "library": "", "ping": true,
 "widgets": [
   {"key": "temperature", "type": "gauge", "label": "Temperature", "unit": "°C", "min": 0, "max": 50, "group": "Climate"},
   {"key": "lamp", "type": "switch", "label": "Lamp"},
   {"key": "mode", "type": "select", "label": "Mode", "options": ["auto", "manual"]},
   {"key": "restart", "type": "button", "label": "Restart", "confirm": true}]}
```

**Values**, all or only those that changed. Also after a control changed one,
or the page does not show it:

```json
{"type": "data", "values": {"temperature": 21.5, "lamp": true, "mode": "auto"}}
```

**The answer to a command**, within ten seconds:

```json
{"type": "result", "id": "c1", "ok": true, "text": ""}
{"type": "result", "id": "c2", "ok": false, "text": "the tank is empty"}
```

**A line for the messages**, level `info`, `warning` or `alert`:

```json
{"type": "message", "text": "The door was opened", "level": "alert"}
```

**The answer to a ping:**

```json
{"type": "pong"}
```

**A picture**: one JPEG as one binary message, only while `watch` is on.

### You get

| Message | Meaning |
|---|---|
| `{"type":"welcome","time":1798286708}` | You are connected. |
| `{"type":"command","id":"c1","key":"lamp","value":true}` | Someone used a control. Do it, then send a `result`. |
| `{"type":"watch","on":true}` | Someone looks at the camera: send pictures until `"on":false`. |
| `{"type":"ping"}` | Are you there? Send a `pong` at once. |
| `{"type":"error","text":"..."}` | Something you sent was not accepted, and why. |

Ignore types you do not know: there may be more later.

When the connection breaks, wait a few seconds before you try again, and longer
each time it fails. An answer of 401 means that the token is wrong or the
device was removed.

## Widgets

| `type` | Looks like | `value` of a command |
|---|---|---|
| `value` | a number with a chart, or text | |
| `gauge` | a scale from `min` to `max` | |
| `light` | a lamp: `true` or `false` | |
| `camera` | live pictures | |
| `button` | a button | `null` |
| `switch` | a switch | `true` or `false` |
| `slider` | from `min` to `max` by `step` | a number |
| `number` | a field | a number |
| `text` | a field | text, up to 500 characters |
| `select` | a list of `options` | one of them |
| `color` | a colour | `"#rrggbb"` |

`key` and `type` are needed. `label`, `unit`, `group`, `min`, `max`, `step`,
`options` and `confirm` are optional. Keys have up to 40 letters, digits, `_`
and `-`.

**Check what you get.** The page keeps to `min`, `max` and `options`, but your
program should too: people can add a control for any key on the dashboard.

## Limits

100 keys and 60 widgets per board, 32 KB per message, 1 MB per picture, 20
messages a second. History is kept for 30 days as one average per minute. The
people who run the relay can change the number of keys and of days.
Values are numbers, `true`, `false` or text.

## MicroPython

```python
import urequests
TOKEN = "edt_..."
r = urequests.post("https://tunnels.eneontechnologies.com/_eneon/iot/data",
                   headers={"Authorization": "Bearer " + TOKEN},
                   json={"values": {"temperature": 21.5}})
for c in r.json()["commands"]:
    print(c["key"], c["value"])
r.close()
```

MicroPython's `urequests` does not check the server's certificate by default.
Someone who controls the network could then read the token.
