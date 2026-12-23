# How to add commands, values and buttons to the console

A command registered once works on the serial port and in the browser. Values and buttons appear in the page's **Device** tab.

## Add a command

```cpp
base.console().addCommand("led",
  [](const CmdArgs& a, Print& out) {
    if (a.is(0, "on"))       { digitalWrite(LED, HIGH); out.println("on"); }
    else if (a.is(0, "off")) { digitalWrite(LED, LOW);  out.println("off"); }
    else                     out.println("usage: led on|off");
  },
  "led on|off");
```

- Handlers run on the loop task, so any library API is safe to call.
- Return quickly. For the browser, the output is collected and sent as one message.
- [`CmdArgs`](../reference/console.md#cmdargs) reads the arguments.

## Run commands from the serial port or your own source

`base.console().poll(Serial)` in `loop()` reads lines from the serial port without blocking and runs them, with output to the port.

To run a line from any other source, call `base.console().execute(line, out)`.

## Show values and buttons in the Device tab

```cpp
// setup(), after base.begin()
base.status().add("temp", "Temperature");
base.status().add("relay", "Relay");
base.status().addButton("Toggle relay", "relay toggle");   // runs that console command

// loop() or any task, whenever a value changes
base.status().set("temp", String(sensor.read(), 1) + " C");
base.status().set("relay", relayOn ? "on" : "off");
```

- The tab appears once you define a value or a button.
- Push values with `set()` from any task, but not from an ISR.
- A button runs its command as if it were typed in the console: the same handler, login and log. The command's output shows under the buttons. Register the command with `addCommand()` as usual.
- The page shows everything as text and refreshes the tab every 2 s while it is open.

To open the page on this tab while the device is its own access point, set `cfg.apLandingTab = "device"`.

The limits are in the [C++ API reference](../reference/api.md#devicestatus).
