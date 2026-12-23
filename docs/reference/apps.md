# App framework reference

The types in `App.h` and the behaviour of `AppManager` (`base.apps()`). `-DESPBASE_NO_APPS` compiles all of it out, along with `base.apps()`, the `app` command, `/api/apps` and the `boot_app` key.

## AppInfo

| Field | Meaning |
| --- | --- |
| `id` | Stable identifier for the console, the API and `boot_app`. Must be unique. |
| `name` | Human readable name, for launchers. |
| `tickHz` | Tick rate. 0 = every loop iteration. |
| `drawHz` | Upper limit on redraws. 0 = no limit. Drawing also needs `requestDraw()`. |
| `order` | Position in the registry, lowest first. |
| `flags` | Any of the flags below. |

| Flag | Effect |
| --- | --- |
| `AppTickInBackground` | Keeps ticking while another app covers it. For timers and players. |
| `AppOverlay` | Draws on top of the app below instead of replacing it. For dialogs and toasts. |
| `AppHidden` | A service. Opened at start, always ticks, never drawn, never on the stack, cannot be opened. |

## Callbacks

All callbacks run on the loop task.

| Callback | Called |
| --- | --- |
| `begin(base)` | Once per app, from `start()`. Register console commands and look up other apps here. |
| `open(args)` | When the app becomes foreground. Services get it once at start. |
| `pause()` | When another app is pushed on top. |
| `resume(result)` | When the app above closes. `result` comes from `pop(result)`, 0 for Back and home. |
| `close()` | When the app is popped, replaced or cleared by `popToRoot()`. |
| `tick(dtMs)` | At `tickHz`. `dtMs` is the real time since the previous tick. A tick slower than 20 ms is logged as an overrun, at most every 10 s per app. |
| `draw(frame)` | When the app is dirty and `drawHz` allows. |
| `input(ev)` | Foreground app only. Return true to consume the event. |

## Registration

`REGISTER_APP(Type);` creates a static instance and adds it to `AppRegistry` at static init time. It needs an unqualified type name. For a type in a namespace, write the two lines yourself:

```cpp
static ns::MyApp myApp;
static espbase::AppRegistrar myAppReg(myApp);
```

`AppRegistry::find("id")` returns a registered app.

## AppManager

| Member | Does |
| --- | --- |
| `start(frame, present, homeId)` | Starts the manager. Call it once, after `base.begin()`. `present(frame)` runs once per redraw. Without a frame the apps still tick and `draw()` is never called. |
| `push(id, args)` | Opens an app on top of the foreground app. |
| `pop(result)` | Closes the foreground app and hands `result` to the app below. |
| `replace(id, args)` | Closes the foreground app and opens another in its place. |
| `popToRoot()` | Closes every app above the root. |
| `setIdleTimeout(ms)` | Pops to the root when no input arrived for that long. |
| `input(ev)` | Queues an `InputEvent`. Safe from any task. |
| `inputFromISR(ev)` | Queues an `InputEvent` from an interrupt. |
| `key(code, value)` | Queues a plain press. |

### Navigation requests

`push`, `pop`, `replace` and `popToRoot` are checked immediately and applied at the end of the loop iteration. A request returns false, and in most cases logs why, when:

- the id is unknown
- the app is a service
- the app is already on the stack
- the stack is full (8 entries)
- it would pop the root
- another transition is already pending
- the manager has not started

### Root app

The root app at start is the first of these that exists:

1. the stored `boot_app`
2. the `homeId` passed to `start()`
3. the first visible app

`boot_app` changes when the root itself is replaced, or with `app boot <id>`. `app boot -` clears it.

## Input

| | Values |
| --- | --- |
| Built-in codes | `Back`, `Select`, `Up`, `Down`, `Left`, `Right` |
| Project codes | from `InputCode::User` up |
| Event types | `Press`, `Release`, `LongPress`, `Turn` (value = steps), `Touch`, `Custom` |

`Back` is the only code the manager interprets. An unconsumed Back press pops the foreground app, except the root.

## Console and HTTP

The `app` command is in the [Console reference](console.md#app). `GET /api/apps` returns the registry and the stack.
