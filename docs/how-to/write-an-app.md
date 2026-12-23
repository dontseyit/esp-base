# How to write an app

An app is a C++ class compiled into the firmware. `AppManager` runs the apps from `base.loop()`, and your project supplies the drawing surface and the input. [The app framework](../explanation/apps.md) explains the model.

## 1. Define the frame

Define `struct Frame` inside `namespace espbase`. It can be a sprite, a canvas, a character grid, or a thin wrapper around your graphics library's canvas.

```cpp
// Frame.h
namespace espbase {
struct Frame { /* your drawing surface */ };
}
```

## 2. Write the app

```cpp
#include <EspBase.h>
#include "Frame.h"   // your definition of espbase::Frame

using namespace espbase;

class ClockApp : public App {
 public:
  ClockApp() : App({.id = "clock", .name = "Clock", .tickHz = 1, .drawHz = 2, .order = 10}) {}

  void open(const String&) override { requestDraw(); }
  void tick(uint32_t) override { requestDraw(); }          // content changes every second
  void draw(Frame& f) override { /* draw the time into f */ }
  bool input(const InputEvent& ev) override {
    if (ev.type == InputEvent::Press && ev.code == InputCode::Select) {
      manager().push("confirm", "Reboot now?");
      return true;
    }
    return false;                                            // unconsumed Back closes the app
  }
};
REGISTER_APP(ClockApp);
```

Nothing draws unless something called `requestDraw()`. The [App framework reference](../reference/apps.md) lists the `AppInfo` fields, the flags and the callbacks.

## 3. Start the manager

Start it once, after `base.begin()`:

```cpp
static Frame frame;
base.apps().start(&frame, [](Frame& f) { display.push(f); }, "home");
```

The second argument runs once per redraw. Put the display transfer there. The third is the id of the home app, which becomes the root unless `boot_app` is stored.

On a headless device, call `start()` without a frame.

## 4. Feed the input

Turn buttons, encoders or touch into `InputEvent`s:

```cpp
void loop() {
  base.loop();
  if (selectPressed()) base.apps().key(InputCode::Select);   // your debounced read
}
```

`key(code, value)` sends a plain press. `input(ev)` is safe from any task, and `inputFromISR(ev)` from an interrupt.

## Open and close apps

Call `push(id, args)`, `pop(result)`, `replace(id, args)` or `popToRoot()` on `manager()`. To chain navigation, issue the next request from `open()` or `resume()`, because only one request can be pending.

To return to the root after a time without input, call `base.apps().setIdleTimeout(ms)`.

## Run a service or a dialog

- For a background service, give the app the `AppHidden` flag. Other apps find it with `AppRegistry::find("id")` and a `static_cast`. The example clock reads the heartbeat service this way.
- For a dialog or a toast, give the app the `AppOverlay` flag.
- To keep a visible app ticking while another covers it, use `AppTickInBackground`.

## Store per-app settings

Use a `ConfigStore` with the app id as namespace. See [How to store settings](store-settings.md#store-other-data).

## Choose the app the device boots into

`app boot <id>` stores `boot_app`, and `app boot -` clears it. Replacing the root app also stores it.

## If something goes wrong

The [Troubleshooting](../reference/troubleshooting.md#apps) table covers a missing app, a crash before `setup()` and tick warnings.
