# How to add HTTP routes and pages

`base.web()` is the `AsyncWebServer`. Your routes and pages live on it next to the built-in console.

## Add a route

```cpp
base.web().on("/api/state", HTTP_GET, [](AsyncWebServerRequest* r) {
  r->send(200, "application/json", "{\"led\":true}");
});

base.web().on("/api/led", HTTP_POST, [](AsyncWebServerRequest* r, JsonVariant& json) {
  ledRequested = json["on"] | false;   // a flag the loop task acts on
  r->send(200, "application/json", "{\"ok\":true}");
});
```

- Register routes in `setup()`, after `base.begin()`.
- Handlers run on the async_tcp task. Never block or call `delay()`. Reading state is fine. Hand changes to the loop task with a flag or a queue.
- JSON bodies use ArduinoJson 7 through the handler signature shown above.
- Put anything that changes state under `/api/`. Routes under `/api/` and `/app/` get the origin check and, with a password, the login before your handler runs.

## Serve a page of your own

For a UI beyond values and buttons, serve your page under `/app/` and name it in the config. The console then shows a link to it in its tab bar.

```cpp
cfg.appPage = "/app/";          // before base.begin()
cfg.appPageTitle = "Dashboard";
base.begin(cfg);
base.web().on("/app/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", kDashboardHtml); });
```

- Everything under `/app/` is behind the console login, so the page's own calls to `/api/...` need no login of their own.
- A page anywhere else is public, even with a password set. `appPage` refuses such a path with an error in the log.
- The page is yours: its HTML, scripts and Content-Security-Policy. Serve it from flash (`PROGMEM`, gzipped) or from LittleFS with `serveStatic("/app/", LittleFS, "/www/")`.

## Replace the portal

The console shows end users more than a consumer product should. To serve a portal of your own at `/`, where the captive portal opens, move the console page or turn it off:

```cpp
cfg.consolePath = "/console";   // or "" for no console page
base.begin(cfg);
base.web().on("/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", kPortalHtml); });
```

- Your portal uses the same JSON API as the console: `/api/wifi/scan` and `/api/wifi` to join a network, `/api/settings`, `/api/status` and `/api/info`. The [HTTP and WebSocket API reference](../reference/http-api.md) describes them.
- Moving or removing the page changes nothing else. The API, the WebSocket with its commands, and OTA all stay. Set `webPassword` before shipping, because without it anyone on the network can use them.
- The console login covers the console page wherever it is. Your page at `/` is public, but its calls to `/api/` need the password when one is set, WiFi setup included.
- The path must start with `/`, contain no `*`, and stay out of `/api/`, `/app/`, `/ws` and `/update`. Otherwise no console page is served and the log says why.

`cfg.webUi = false` also keeps the API and the WebSocket without serving the built-in page, for a project that ships its own UI. The project's page can live at `/` on `base.web()` and use the same `/api` routes and `/ws` protocol.
