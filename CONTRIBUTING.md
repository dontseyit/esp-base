# Contributing

Issues and pull requests are welcome. Small, focused changes land fastest.

## Repository layout

```
src/                  the library (namespace espbase)
src/web/              generated page header, committed
webui/                index.html, app.js, style.css
tools/build_web.py    webui/ -> src/web/index_html_gz.h
tools/check_version.py  every version pin must agree
test/                 host unit tests (pio test -e native); test/fakes stands in for the Arduino core, FreeRTOS and the WiFi driver
examples/Blank/       project template: platformio.ini and a ten line sketch
examples/Minimal/     app framework: text Frame, launcher, clock, dialog, service
docs/                 the documentation
.github/workflows/    CI
platformio.ini        builds the examples against the library for every target
library.json          PlatformIO manifest; library.properties is the Arduino one
```

## Build

```sh
pio run                                   # tier 1: esp32, esp32s3, esp32c3, examples/Minimal
pio run -e esp32c6 -e esp32s2 -e esp32p4  # tier 2
pio run -e esp32s3 -t upload -t monitor
PLATFORMIO_SRC_DIR=examples/Blank pio run -e esp32-lean -e esp32c3-noweb   # module flags, from the Blank sketch
pio test -e native                        # host unit tests
python tools/build_web.py --check         # generated web header matches webui/
python tools/check_version.py             # every version pin agrees
```

CI runs the same set and fails on any compiler warning from `src/` or `examples/`.

`platformio.ini` links the library into the example with `symlink://.`, so edits in `src/` are picked up directly. PlatformIO converts `.ino` files only at the root of `src_dir`. That is why the module-flag builds switch the source directory with `PLATFORMIO_SRC_DIR` instead of a source filter.

To try the template as a consumer would, copy `examples/Blank` somewhere and change its `lib_deps` to `symlink:///path/to/esp-base`.

## Tests

`pio test -e native` builds each `test/test_*` folder on the host. The tests include the library source they exercise directly. `test/fakes/` stands in for the Arduino core, FreeRTOS and the WiFi driver, so the sources, `WifiManager.cpp` among them, compile unchanged.

Coverage includes request checks, command parsing and registry, logging, key helpers, project settings, the app registry and WiFi state transitions. The web server and app manager are checked on hardware.

A new pure function goes into a file without Arduino includes when it can (`Keys.cpp`, `WebGuard.h`), and gets a test.

## Web UI

1. Edit `webui/`. It is plain HTML, CSS and JS with no framework and no build dependencies.
2. Run `python tools/build_web.py` to regenerate `src/web/index_html_gz.h`, then commit it. Consumer builds never run scripts.
3. Flash or OTA the example to try it. The ETag changes with the content, so browsers pick up the new page.

`python tools/build_web.py --check` fails when the header is stale or the page exceeds 20 KB gzipped. CI runs it.

## Style

`.clang-format` (Google based, 150 columns, pointers left, short case labels on one line) and `.editorconfig` hold the rules: two-space indent, braces on every branch, `_member` names. Run `clang-format -i` on the files you touch. CI does not enforce it, reviewers do.

## CI

| Job | Does |
| --- | --- |
| checks | `build_web.py --check`, `check_version.py` and the host unit tests |
| build | `examples/Minimal` on all six chip targets, `examples/Blank` with `ESPBASE_NO_OTA ESPBASE_NO_APPS ESPBASE_LOG_MAX_LEVEL=2` and with `ESPBASE_NO_WEB ESPBASE_NO_APPS`. Fails on any compiler warning from `src/` or `examples/`. |
| release | on `X.Y.Z` tags, attaches the example binaries to the GitHub release |

Actions are pinned to commit SHAs, which Dependabot updates once a month (`.github/dependabot.yml`). The default token is read-only, and PlatformIO and the platform are pinned to fixed versions.

## Extending the library

- A new module is a class with `begin()` and `loop()`. Make it a member of `EspBase`, start it in `EspBase::begin()`, call it from `EspBase::loop()` and expose it through an accessor. If a project could reasonably not want it, give it an `ESPBASE_NO_x` switch and a CI build.
- Work that arrives from other tasks goes through a queue or a flag. Only the loop task changes state.
- A new persisted key gets its name and type, owner, and reboot policy in `Keys.h` and `Defs[]` in `Keys.cpp`. Keys are 15 characters max. `test/test_config_keys` checks the table and helpers.
- A chip difference becomes a function in `ChipInfo.h`. There is no `#if` on targets anywhere else.
- Commands are registered in `EspBase::registerBuiltins()` or in the module's `begin()`, on `Console`, never on the web side.
- Everything is in `namespace espbase`. Macros stay global and carry the `ESPBASE_` or `LOG_` prefix.

## Review checklist

- [ ] Nothing blocks; no `delay()` in loop paths.
- [ ] No `Serial` in `src/`, no GPIO numbers, no literal core ids.
- [ ] Chip checks only in `ChipInfo.h`, through `SOC_*` macros.
- [ ] Cross-task hand-offs use a queue, a mutex or a flag.
- [ ] Routes that change state live under `/api/`, so the origin check and the login cover them.
- [ ] No secrets in logs, command output or API responses.
- [ ] Builds with every module switch; warning free on every target; `build_web.py --check` and `pio test -e native` pass.
- [ ] README, docs and CHANGELOG updated.

## Versioning

The project uses semantic versioning. The public API is the headers, the persisted NVS keys, the console commands, the HTTP routes and the WebSocket message shapes.

| Change | Release |
| --- | --- |
| Adding a config field with a default, a command, a route or a JSON field | minor |
| Renaming or removing any of those, changing a default that alters behaviour, or changing a persisted key | major |
| Fixes | patch |

When a name must go, keep the old one for one minor release marked `[[deprecated]]`. Keep `CHANGELOG.md` current in the same pull request.

## Release

1. Check on each tier 1 board:
   - The AP appears when no network is reachable, and the captive portal opens.
   - `wifi set` connects without a reboot.
   - The device reconnects after a router power cycle.
   - `time` shows the clock from `ntp` after the first connection, and from `browser` when the console is opened on the access point.
   - Four console clients work at once.
   - Free heap is stable after an hour of logging.
   - espota and browser OTA both succeed, and a wrong OTA password is rejected.
   - An update that crashes in `setup()` rolls back.
2. Bump the version in `library.json`, `library.properties` and `ESPBASE_VERSION` in `EspBaseConfig.h`.
3. Bump the pinned tags in `README.md`, `docs/how-to/set-up-a-project.md` and `examples/Blank/platformio.ini`.
4. Update `CHANGELOG.md`.
5. Run `python tools/check_version.py`.
6. Publish a GitHub release with the matching `X.Y.Z` tag (no `v`). CI checks the tag and pins and attaches the example binaries.

Consumers pin the tag in `lib_deps`.
