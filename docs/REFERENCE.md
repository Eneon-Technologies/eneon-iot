# EneonIoT: every function

What each function does, what it takes, and an example. New here? Start with
the [README](../README.md) and the example **Hello**.

All examples assume this at the top of your sketch:

```text
#include <EneonIoT.h>
EneonIoT eneon;
```

| I want to… | Use |
|---|---|
| show a number, text, or on/off | [`value`](#value), [`gauge`](#gauge), [`light`](#light) |
| let people press or set something | [`onButton`](#onbutton), [`onSwitch`](#onswitch), [`onSlider`](#onslider), [`onNumber`](#onnumber), [`onText`](#ontext), [`onSelect`](#onselect), [`onColor`](#oncolor), [`onCommand`](#oncommand) |
| arrange the page | [`group`](#group), [`confirm`](#confirm), [`name`](#name) |
| connect | [`begin`](#begin), [`addWiFi`](#addwifi), [`loop`](#loop), [`connected`](#connected), [`debug`](#debug) |
| send values and news | [`set`](#set), [`message`, `warning`, `alert`](#message-warning-alert) |
| answer a person who pressed something | [`fail`](#fail) |
| show live pictures | [`camera`](#camera), [`picture`](#picture), [`watched`](#watched) |
| run on a battery | [`report`](#report) |
| know the time, or do something every few seconds | [`time`](#time), [`EneonTimer`](#eneontimer) |

**The order in `setup()`:** describe the page, `set()` how things are at the
start, then `begin()`. In `loop()`: call `eneon.loop()`, and `set()` new values.

**Keys.** Most functions take a `key` first: your own short name for the thing,
such as `"temp"`. Up to 40 letters, digits, `_` and `-`. Each key is used once.
The **label** is what people read on the page (up to 60 characters; without one
they see the key).

---

## Show something

These describe a card. The card shows the values you send with [`set`](#set)
under the same key.

### value

```text
value(key, label = "", unit = "")
```

A number with a small chart, or text.

- `unit`: shown after the number, up to 12 characters.

```cpp
eneon.value("humidity", "Humidity", "%");
eneon.set("humidity", 48.5);
```

### gauge

```text
gauge(key, label, unit, min, max)
```

A number on a scale from `min` to `max`. A value outside is still shown as a
number; the scale stops at its end.

```cpp
eneon.gauge("temp", "Temperature", "°C", 0, 50);
eneon.set("temp", 21.46, 1); // shows 21.5
```

### light

```text
light(key, label = "")
```

A lamp that is on or off. People can see it, not press it. For something they
can switch, use [`onSwitch`](#onswitch).

```cpp
eneon.light("door", "Door open");
eneon.set("door", digitalRead(5) == HIGH);
```

---

## Let people control something

Each of these adds a control, and takes a function of yours that runs on the
board when someone uses it. Your function runs inside `eneon.loop()`: keep it
short, without a long `delay()`.

A control **keeps the value it was set to**. When something else changes it, such
as a real button on the board, call [`set`](#set) with the same key so that the
page follows. When it did not work, call [`fail`](#fail).

### onButton

```text
onButton(key, label, function)
```

A button. Your function gets nothing.

```cpp
eneon.onButton("water", "Water the plants", [] {
  eneon.message("Watering now");
});
```

### onSwitch

```text
onSwitch(key, label, function(bool on))
```

A switch. `on` is `true` or `false`.

```cpp
eneon.onSwitch("lamp", "Lamp", [](bool on) { digitalWrite(2, on); });
```

### onSlider

```text
onSlider(key, label, min, max, function(float value), step = 1)
```

A slider. `value` is never outside `min` and `max`. `step` comes last, after
your function.

```cpp
eneon.onSlider("fan", "Fan", 0, 100, [](float percent) {
  analogWrite(4, percent * 255 / 100);
}, 5); // in steps of 5
```

### onNumber

```text
onNumber(key, label, function(float value))
```

A field for any number. Check it: people can type anything.

```cpp
eneon.onNumber("wanted", "Wanted temperature", [](float t) {
  if (t < 5 || t > 30) {
    eneon.fail("choose 5 to 30 degrees");
    return;
  }
  Serial.println(t);
});
```

### onText

```text
onText(key, label, function(const String &text))
```

A field for text, up to 500 characters.

```cpp
eneon.onText("note", "Text on the display", [](const String &text) { Serial.println(text); });
```

### onSelect

```text
onSelect(key, label, {"a", "b", ...}, function(const String &choice))
```

A list to choose from, up to 30 choices. `choice` is always one of yours.

```cpp
eneon.onSelect("mode", "Mode", {"automatic", "manual", "off"}, [](const String &mode) {
  if (mode == "off") digitalWrite(2, LOW);
});
```

### onColor

```text
onColor(key, label, function(uint8_t r, uint8_t g, uint8_t b))
```

A colour. Red, green and blue go from 0 to 255.

```cpp
eneon.onColor("strip", "LED strip", [](uint8_t r, uint8_t g, uint8_t b) {
  Serial.printf("%d %d %d\n", r, g, b);
});
```

### onCommand

```text
onCommand(function(const String &key, const EneonValue &value))
```

For controls that are **not** in your program: those you added on the dashboard
with **Edit page → Add**. One function gets all of them, so look at the key. See
[`EneonValue`](#eneonvalue) for what you can do with the value.

```cpp
eneon.onCommand([](const String &key, const EneonValue &value) {
  if (key == "pump") digitalWrite(4, value.toBool());
  else eneon.fail("this board has no " + key);
});
```

### fail

```text
fail(why)
```

Call it inside one of the functions above when it did not work. The person who
pressed reads `why`, and the control goes back to where it was.

```cpp
eneon.onSwitch("pump", "Pump", [](bool on) {
  if (on && digitalRead(5) == LOW) {
    eneon.fail("the tank is empty");
    return;
  }
  digitalWrite(4, on);
});
```

---

## Arrange the page

### group

```text
group(name)
```

Everything you add after it stands under this heading. `group("")` ends it.

```cpp
eneon.group("Climate");
eneon.gauge("temp", "Temperature", "°C", 0, 50);
eneon.group("Lights");
eneon.onSwitch("lamp", "Lamp", [](bool on) { digitalWrite(2, on); });
```

### confirm

```text
confirm()
```

The control you added just before it asks "are you sure?" first.

```cpp
eneon.onButton("restart", "Restart the board", [] { ESP.restart(); });
eneon.confirm();
```

### name

```text
name(board, firmware = "")
```

What the dashboard says about the board: what it is, and the version of your
program. Optional; without it you see the type of chip. The device's own name is
the one you gave it on the dashboard.

```cpp
eneon.name("Greenhouse", "1.2");
```

Colours, icons, sizes and other looks are not set in the program: open the
board on the dashboard and press **Edit page**.

---

## Connect

### begin

Call it once, at the end of `setup()`. It does not wait: the connection is made
while [`loop`](#loop) runs. The **device token** comes from the dashboard, under
**Add device → Microcontroller**. Treat it like a password.

**One Wi-Fi network**, joined again whenever it was lost:

```cpp
eneon.begin("wifi name", "wifi password", "device token");
```

**Several networks.** The first that works is used; when it is gone or has no
internet, the next one is tried:

```cpp
const EneonWiFi networks[] = {
  {"home", "password"},
  {"my phone", "password"},
};
eneon.begin(networks, "device token");
```

**The Wi-Fi your program already connects:**

```cpp
eneon.begin(WiFi, "device token"); // or: eneon.begin("device token")
```

**A cable (Ethernet) on an ESP32:** `eneon.begin(ETH, "device token")`.

**Anything else:** give a function that says whether the network is up.

```cpp
eneon.begin([] { return WiFi.isConnected(); }, "device token");
```

Every form takes the address of your own server as one more, last value. Leave
it out for tunnels.eneontechnologies.com.

### addWiFi

```text
addWiFi(name, password = "")
```

One more network for the list, for example from settings you saved. Call it
before `begin()`.

```cpp
eneon.addWiFi("workshop", "password");
eneon.addWiFi("open network");
eneon.begin("device token");
```

### loop

```text
loop()
```

Does all the work: keeps the connection, sends values, runs your functions. Call
it in every round of `loop()`. While your program is stuck in a long `delay()`,
nothing is sent or received, and after about five seconds the board shows as
offline.

### connected

```text
bool connected()
```

`true` while the board is connected to the dashboard.

```cpp
digitalWrite(2, eneon.connected()); // an LED that shows it
```

### debug

```text
debug(Serial)
```

Writes what happens to the serial monitor: joining the Wi-Fi, connecting,
commands, and why something was refused. The first thing to add when it does not
connect. Call it before `begin()`.

```cpp
Serial.begin(115200);
eneon.debug(Serial);
```

---

## Send

### set

```text
set(key, number, decimals = 2)
set(key, true or false)
set(key, text)
```

The new value of a key. Call it as often as you like: it does not wait, and the
newest value of each key is sent up to ten times a second. Values from before
the connection is up are sent once it is.

- **Numbers** with a point are rounded to `decimals`. A number that is NaN, as a
  broken sensor gives, is not sent. Whole numbers may go from -2147483648 to
  2147483647; for larger ones use a `float`.
- **Text** up to 500 characters.
- **While there is no connection** only the last value of each key is kept.
- A key you did not describe gets a card by itself.

```cpp
eneon.set("temp", 21.46, 1);
eneon.set("count", 12);
eneon.set("door", true);
eneon.set("state", "ready");
```

### message, warning, alert

```text
message(text)
warning(text)
alert(text)
```

A line in the board's messages on its page, with the time. The three differ in
how much they stand out. Up to 500 characters. Without a connection the last ten
wait.

Send one when something **changes**, not in every round of `loop()`:

```cpp
static bool dry = false;
bool now = analogRead(A0) < 800;
if (now && !dry) eneon.alert("The soil is dry");
dry = now;
```

### time

```text
uint32_t time()
```

Seconds since 1970 (UTC), from the dashboard. `0` until the board was connected
once.

```cpp
if (eneon.time()) Serial.printf("%u seconds since 1970\n", (unsigned)eneon.time());
```

---

## Live pictures

For boards with a camera, such as the ESP32-CAM. The example **Esp32Cam** has a
whole program.

### camera

```text
camera(key, label, function, fps = 10)
```

Adds a camera card. Your function takes one picture and sends it with
[`picture`](#picture). It is called up to `fps` times a second, and only while
someone looks. One camera per board.

### picture

```text
bool picture(const uint8_t *jpeg, size_t length)
```

Sends one JPEG picture, up to 1 MB. `false` when it could not be sent.

```text
eneon.camera("cam", "Camera", [] {
  camera_fb_t *p = esp_camera_fb_get();
  if (!p) return;
  eneon.picture(p->buf, p->len);
  esp_camera_fb_return(p);
}, 15);
```

### watched

```text
bool watched()
```

`true` while someone looks at the camera, for example to switch on a light.

```cpp
digitalWrite(4, eneon.watched());
```

---

## Boards that sleep

### report

```text
bool report(timeoutMs = 20000)
```

For a board on a battery. It does everything once: waits for the network, sends
what you `set()` and your messages, runs what people pressed meanwhile, and
returns. Then go to sleep. Use it **instead of** `loop()`.

- `timeoutMs`: how long to wait for the network. With several networks about
  15000 for each.
- Gives `true` when the dashboard took the report.
- A value you `set()` while a command runs goes along with the next report, so
  it must be set again after waking up.

```cpp
eneon.value("battery", "Battery", "V");
eneon.set("battery", 3.92);
eneon.begin("wifi name", "wifi password", "device token");
if (!eneon.report()) Serial.println("not sent, trying again next time");
// now sleep: see the example DeepSleep
```

Up to 20 commands wait for a board that sleeps; of each control only the last.

---

## Helpers

### EneonTimer

```text
EneonTimer name(milliseconds)
bool ready()
```

Does something every so often without `delay()`. `ready()` is `true` the first
time and then once every so many milliseconds.

```cpp
static EneonTimer every5s(5000);
if (every5s.ready()) eneon.set("uptime", millis() / 1000);
```

### EneonValue

What [`onCommand`](#oncommand) gives you.

| | |
|---|---|
| `toBool()` | `true` for true, `"on"`, `"true"`, and any number but 0 |
| `toFloat()` | a number; 0 when it is none |
| `toInt()` | a whole number, rounded |
| `toString()` | text |
| `isNull()` | `true` when there is no value, as from a button |
| `json()` | the value as it was sent |

### EneonWiFi

One network, `{"name", "password"}`, for the list in [`begin`](#begin).

### quote

```text
EneonIoT::quote(text)
```

The text as a JSON string, with its quotes. Only useful when you build JSON
yourself.

### ENEON_IOT_VERSION

The version of the library as text, such as `"1.1.1"`.

---

## Limits

| | |
|---|---|
| Things on the page | 60 |
| Keys with a value | 100 |
| Text, messages | 500 characters |
| Choices in `onSelect` | 30 |
| Picture | 1 MB |
| `EneonIoT` objects | one per board |

Not using Arduino? [PROTOCOL.md](PROTOCOL.md) describes the messages, for any
language.
