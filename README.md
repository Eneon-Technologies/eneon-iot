# EneonIoT

Put your ESP32 or ESP8266 on the [Eneon Tunnels](https://tunnels.eneontechnologies.com)
dashboard: see its values, charts and camera, and use its buttons, switches
and sliders, from anywhere. You write the program; the page builds itself from
what your program says it has.

The board makes one encrypted, outgoing connection. There is nothing to set up
on the router.

```cpp
#include <EneonIoT.h>
EneonIoT eneon;

void setup() {
  pinMode(2, OUTPUT);
  eneon.gauge("temp", "Temperature", "°C", 0, 50);
  eneon.onSwitch("lamp", "Lamp", [](bool on) { digitalWrite(2, on); });
  eneon.begin("wifi name", "wifi password", "device token");
}

void loop() {
  eneon.loop();                       // always; no long delay() in loop()
  static EneonTimer every5s(5000);
  if (every5s.ready()) eneon.set("temp", readTemperature());
}
```

No ESP? Anything that can send a web request or open a WebSocket can take
part: [docs/PROTOCOL.md](docs/PROTOCOL.md) describes the JSON, and
[extras/python](extras/python) has a complete Python example.

**[Every function, with examples: docs/REFERENCE.md](docs/REFERENCE.md)**

## Install

1. On the dashboard press **Add device**, choose **Microcontroller**, and copy
   the device token.
2. In the Arduino IDE (2.x), with the esp32 or esp8266 boards installed: open
   the **Library Manager**, search for **EneonIoT** and press **Install**. Say
   yes when it offers to install **WebSockets** by Markus Sattler too.
3. Open **File → Examples → EneonIoT → Hello**, fill in your Wi-Fi and token,
   and upload. The board shows up on the dashboard within seconds.

PlatformIO:

```ini
lib_deps =
  https://github.com/Eneon-Technologies/eneon-iot.git
  links2004/WebSockets
```

Needs esp32 core 3.x, or esp8266 core 3.1 or newer.

> **The token is a password.** Whoever has it can pose as your board. Keep it,
> with your Wi-Fi password, in a file `secrets.h` next to your sketch and out
> of git (the examples look for that file). If it leaks, remove the device on
> the dashboard and add it again.

## Examples

| Example | Shows |
|---|---|
| [Hello](examples/Hello/Hello.ino) | The smallest one: two values and a button |
| [SeveralWiFi](examples/SeveralWiFi/SeveralWiFi.ino) | A list of networks: when one is gone, the next one is used |
| [OwnConnection](examples/OwnConnection/OwnConnection.ino) | Using the connection your program already has |
| [Controls](examples/Controls/Controls.ino) | A greenhouse with every kind of control, alerts and automatic rules |
| [Esp32Cam](examples/Esp32Cam/Esp32Cam.ino) | Live pictures from an ESP32-CAM, with its flash light |
| [DeepSleep](examples/DeepSleep/DeepSleep.ino) | A battery board that wakes up, reports and sleeps |

## Connect

**One Wi-Fi network.** The library joins it, and joins it again whenever it was
lost:

```cpp
eneon.begin("wifi name", "wifi password", "device token");
```

**Several networks.** The first one that works is used. When it goes away, the
board tries it once more and then goes on to the next, round and round until
one works. It also moves on when a network is there but the dashboard cannot be
reached through it for a minute (longer each time, up to ten minutes):

```cpp
const EneonWiFi networks[] = {
  {"home", "password"},
  {"my phone", "password"},
};
eneon.begin(networks, "device token");
```

`eneon.addWiFi(name, password)` adds one more, for example from your settings.
It copies both.

**A connection your program already has.** Give it to `begin()`, up or not yet:

```cpp
eneon.begin(WiFi, "device token");                       // your own Wi-Fi code
eneon.begin(ETH, "device token");                        // an ESP32 with a cable
eneon.begin([] { return modemIsUp(); }, "device token"); // anything else: say when it is up
```

The library then never chooses a network. Keeping the connection is your
program's work; only when `WiFi` was connected and stays away for 20 seconds,
the library asks the board to join the same network again. The connection must
be the ESP's own network (Wi-Fi, `ETH`, PPP), not a separate `Client` object.

`connected()` says whether the board is on the dashboard now. `loop()` does all
of this and must run often. It never waits for the Wi-Fi, but opening the
encrypted connection can take a few seconds.

**On the dashboard** a board shows as offline about five seconds after it lost
its power or its network, with how long ago that was, and as online as soon as
it is back. A program that does not call `loop()` for longer than five seconds
looks offline for that time.

## Say what is on the page

Call these in `setup()`, before `begin()`. The first word is the **key**: the
name you use in `set()` (letters, digits, `_` and `-`, up to 40).

| Shows a value | |
|---|---|
| `value(key, label, unit)` | a number, with a small chart, or text |
| `gauge(key, label, unit, min, max)` | a number on a scale |
| `light(key, label)` | on or off |
| `camera(key, label, take, fps)` | pictures; `take` sends one with `picture()` |

| Can be used | Your function gets |
|---|---|
| `onButton(key, label, f)` | nothing |
| `onSwitch(key, label, f)` | `bool on` |
| `onSlider(key, label, min, max, f, step)` | `float value`, never outside min and max |
| `onNumber(key, label, f)` | `float value`, any number: check it |
| `onText(key, label, f)` | `const String &text` |
| `onSelect(key, label, {"a", "b"}, f)` | `const String &choice`, one of yours |
| `onColor(key, label, f)` | `uint8_t r, g, b` |
| `onCommand(f)` | key and value of controls you added on the dashboard only |

`group("Name")` puts what follows under a heading. `confirm()` after a control
makes the dashboard ask "are you sure?" first.
`name("Greenhouse", "1.0")` says what the board is and the version of your
program.

A value you `set()` without describing it appears by itself too. The owner can
rename, sort, hide and add things on the dashboard with **Edit page**.

## Send

- `set(key, value)`: a number (`set("temp", 21.46, 1)` rounds to 21.5), `true`
  or `false`, or text. Call it as often as you like: the newest value of each
  key is sent up to ten times a second. A number that is NaN, as a broken
  sensor gives, is not sent. After a lost connection the last values are sent
  again.
- `message(text)`, `warning(text)`, `alert(text)`: a line in the board's
  messages on the dashboard.
- `time()`: seconds since 1970 (UTC), once connected.

Inside a control's function, `fail("why")` tells the person that it did not
work, and the control goes back to where it was. Otherwise the control keeps
its new value. Call `set()` with the same key when the board changes it itself,
for example when someone presses a real button.

## Good to know

- **No long `delay()`.** The connection and the controls work only while
  `eneon.loop()` runs often. Use `EneonTimer`.
- **Safety stays on the board.** Wi-Fi fails sometimes. A heater, pump or motor
  needs its own limits and time-outs in your program.
- **Boards that sleep** call `report()` instead of `loop()`: it connects, sends
  everything, runs what was pressed meanwhile, and returns. Up to 20 commands
  wait. With several networks give it more time, about 15 seconds for each:
  `report(45000)`.
- **Pictures** are sent only while someone looks. How many a second depends on
  the size and your Wi-Fi.
- **Memory:** an ESP8266 needs about 25 KB of free memory for the encrypted
  connection. Use an ESP32 for larger projects.
- **It does not connect?** `eneon.debug(Serial)` before `begin()` says what
  happens.
- One `EneonIoT` per board. Limits: 100 keys, 60 things on the page, 1 MB per
  picture.
- **Your own relay:** give its address as the last value of `begin()`. Its
  certificate must come from one of the authorities in
  [src/EneonRoots.h](src/EneonRoots.h).

## Test without a board

`extras/test/build.sh` builds the library for a PC and checks its small parts.
The relay's own tests run that program against a real relay.

## License

MIT, see [LICENSE](LICENSE).
