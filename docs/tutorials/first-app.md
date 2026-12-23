# Your first app

In this tutorial we run the example apps that come with esp-base and add one of our own: a counter that the Up and Down keys change. The example needs no display and no buttons. It logs its 20x4 character screen, and we press the keys from the console.

## Before you begin

- A board and PlatformIO, as in [Your first device](first-device.md).
- A clone of the [esp-base repository](https://github.com/dontseyit/esp-base).

## Step 1: Flash the example

The repository's `platformio.ini` builds [`examples/Minimal`](../../examples/Minimal/). From the repository root, flash it and open the serial monitor:

```sh
pio run -e esp32 -t upload -t monitor
```

For an ESP32-S3 use `-e esp32s3`, and for an ESP32-C3 use `-e esp32c3`.

Among the boot lines you should see the apps start and the first screen:

```
[I] apps: 4 app(s), root "home"
[I] frame: |esp-base apps       |> Clock             |                    |                    |
```

A `frame:` line is the whole screen: four rows of 20 characters, separated by bars. The root app is a launcher, and it lists one app, the clock. The output in this tutorial leaves out the timestamp at the start of each log line.

## Step 2: List the apps

Type `app list` in the serial monitor:

```
* home         Home                 order    0  tick   0 Hz  draw   0 Hz   foreground
  clock        Clock                order   10  tick   1 Hz  draw   2 Hz   closed
  confirm      Confirm              order  900  tick   0 Hz  draw   0 Hz  [overlay]  closed
  heartbeat    Heartbeat            order 1000  tick   1 Hz  draw   0 Hz  [service]  service
```

Notice the `*` in front of `home`: it marks the foreground app. The launcher shows neither `confirm` nor `heartbeat`. One is a dialog and the other a background service.

## Step 3: Press keys

The launcher's cursor is on the clock. Press Select:

```
app key select
```

The console answers `sent`, and the clock opens on top of the launcher:

```
[I] apps: open clock (depth 2)
[I] frame: |Up 00:00:42         |Beat 42             |192.168.1.50        |select: reboot      |
```

The third row shows the IP address, or the WiFi state while the device is not connected. A new `frame:` line appears every second, because the clock redraws once a second.

Press Select again:

```
app key select
```

```
[I] apps: open confirm (depth 3)
[I] frame: |Up 00:00:45         |[Reboot now?       ]|[select=yes back=no]|select: reboot      |
```

Notice that the first and last rows still show the clock. The dialog is an overlay: it draws on top of the app below it. The `frame:` lines have stopped, because the clock is paused while the dialog covers it.

Press Back to dismiss the dialog. Select would answer yes and reboot the board.

```
app key back
```

```
[I] apps: close confirm (result 0)
```

The clock runs again, and its `frame:` lines are back. Press Back once more to leave it:

```
app key back
```

```
[I] apps: close clock (result 0)
[I] frame: |esp-base apps       |> Clock             |                    |                    |
```

We are back at the launcher. The example also returns here by itself after two minutes without a key.

## Step 4: Write the counter

Open `examples/Minimal/apps.cpp`. Add this class at the end of the file, above the last line (`#endif  // ESPBASE_NO_APPS`):

```cpp
class CounterApp : public App {
 public:
  CounterApp() : App({.id = "counter", .name = "Counter", .order = 20}) {}

  void open(const String&) override { requestDraw(); }
  bool input(const InputEvent& ev) override {
    if (ev.type != InputEvent::Press) {
      return false;
    }
    if (ev.code == InputCode::Up) {
      _count++;
    } else if (ev.code == InputCode::Down) {
      _count--;
    } else {
      return false;  // an unconsumed Back closes the app
    }
    requestDraw();
    return true;
  }
  void draw(Frame& f) override {
    f.clear();
    f.textf(0, 0, "Count %d", _count);
    f.text(3, 0, "up/down, back");
  }

 private:
  int _count = 0;
};
REGISTER_APP(CounterApp);
```

The app has an id, a name and a place in the launcher (`order` 20, after the clock's 10). It changes its number on Up and Down, asks for a redraw, and draws two rows.

## Step 5: Run the counter

Flash again:

```sh
pio run -e esp32 -t upload -t monitor
```

The launcher now lists two apps:

```
[I] apps: 5 app(s), root "home"
[I] frame: |esp-base apps       |> Clock             |  Counter           |                    |
```

Notice that we did not touch the launcher. `REGISTER_APP` added the counter to the registry, and the launcher lists what the registry holds.

Move the cursor down and open the counter:

```
app key down
app key select
```

```
[I] frame: |esp-base apps       |  Clock             |> Counter           |                    |
[I] apps: open counter (depth 2)
[I] frame: |Count 0             |                    |                    |up/down, back       |
```

Press Up twice:

```
app key up
app key up
```

```
[I] frame: |Count 1             |                    |                    |up/down, back       |
[I] frame: |Count 2             |                    |                    |up/down, back       |
```

Press Back. The counter did not consume that key, so the manager closed it:

```
app key back
```

```
[I] apps: close counter (result 0)
[I] frame: |esp-base apps       |  Clock             |> Counter           |                    |
```

Now open the counter by its id instead of through the launcher:

```
app open counter
```

```
opening
[I] apps: open counter (depth 2)
[I] frame: |Count 2             |                    |                    |up/down, back       |
```

Notice that the count is still 2. The app object lives as long as the firmware runs, so its members keep their values while the app is closed.

## What you've built

You have an app with its own input handling and screen, registered in the example launcher and driven from the console without any hardware.

## Next steps

- [How to write an app](../how-to/write-an-app.md): a real display as the frame, buttons as input, navigation between apps.
- [The app framework](../explanation/apps.md): the lifecycle and what the manager does in each loop iteration.
- [App framework reference](../reference/apps.md)
