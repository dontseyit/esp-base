# The app framework

Apps are how you build a product with a UI on esp-base. They separate the fundamentals (network, settings, console) from the application. Each app is a C++ object compiled into the firmware. `AppRegistry` collects the apps at static init time, and `AppManager` runs them from `base.loop()`: it ticks and draws each one at its declared rates, keeps a navigation stack, and applies transitions at the end of the loop iteration. The drawing surface (`espbase::Frame`) and the input source belong to your project.

A single purpose device does not need any of this: write it in the sketch and never call `base.apps()`. `-DESPBASE_NO_APPS` compiles the framework out.

## Lifecycle

```mermaid
stateDiagram-v2
  [*] --> Registered: REGISTER_APP at static init
  Registered --> Ready: begin() from start()
  Ready --> Foreground: pushed or chosen as root, open(args)
  Foreground --> Paused: another app pushed, pause()
  Paused --> Foreground: app above closed, resume(result)
  Foreground --> Ready: popped or replaced, close()
  Paused --> Ready: popToRoot, close()
```

The [reference](../reference/apps.md#callbacks) says when each callback is called.

## One AppManager iteration

1. Queued input goes to the foreground app. An unconsumed Back press pops it, except the root.
2. Due apps tick: the foreground, the services, and paused apps with `AppTickInBackground`. After a stall an app ticks once and resyncs instead of catching up.
3. If any app in the draw chain is dirty and the foreground's `drawHz` allows, the chain draws bottom-up and `present(frame)` is called once.
4. At most one pending transition is applied.
5. The idle timeout pops to the root when no input arrived for `setIdleTimeout(ms)`.

## Navigation

`push(id, args)`, `pop(result)`, `replace(id, args)` and `popToRoot()` are checked immediately and applied in step 4. An app can therefore close itself from its own `tick()` or `input()`.

```mermaid
sequenceDiagram
  participant C as clock
  participant M as AppManager
  participant D as confirm
  C->>M: push("confirm", "Reboot now?") from input()
  Note over M: end of loop iteration
  M->>C: pause()
  M->>D: open("Reboot now?")
  D->>M: pop(1) from input()
  Note over M: end of loop iteration
  M->>D: close()
  M->>C: resume(1)
```

## Drawing

The library only passes `Frame&` around and never looks inside, so the frame can be whatever your display needs.

The draw chain is the topmost opaque app plus every overlay above it. The whole chain redraws together, so an overlay never has to restore what is under it.

Nothing draws unless something called `requestDraw()`, so a static screen costs nothing.

## Timing

The scheduler is cooperative: a slow tick delays everything, WiFi and the console included. Long work has to be split across ticks.

## The example

[`examples/Minimal`](../../examples/Minimal/) has a 20x4 character `Frame` that is logged whenever it changes, and four apps: a launcher as root, a clock, an overlay confirm dialog and a hidden heartbeat service. [Your first app](../tutorials/first-app.md) drives it from the console.
