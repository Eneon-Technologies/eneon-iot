# Changes

## 1.1.1

- **A board that loses its power is shown as offline within seconds**, also
  when the dashboard is behind a proxy such as Cloudflare. The proxy could
  answer in the board's place, and the board stayed online. The library now
  answers the dashboard itself. Programs need no changes.

## 1.1.0

- **The Wi-Fi comes back by itself.** When it is lost, the library drops the
  dead connection at once, joins the Wi-Fi again and reconnects to the
  dashboard. Before, a board could hang on the old connection for up to a
  minute.
- **Several Wi-Fi networks:** `begin(networks, token)` with a list of names and
  passwords, or `addWiFi(name, password)`. When one is gone, refuses the
  password or has no internet, the next one is tried.
- **Your own connection:** `begin(WiFi, token)`, `begin(ETH, token)` or a
  function that says when the network is up. `begin(token)` works as before.
- The first connection to the dashboard starts as soon as there is a network,
  and a dead one is noticed after about 20 seconds instead of 55.
- New examples: SeveralWiFi and OwnConnection.

Programs written for 1.0.0 work without changes. New: with
`begin(wifi, password, token)` the library joins the Wi-Fi again itself and
turns the ESP's own auto-reconnect off. The Wi-Fi password is no longer stored
in the board's flash.

## 1.0.0

- The first version.
