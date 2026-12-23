# How to store settings

Settings live in NVS. Use `base.settings()` for values the user edits in the browser or the console, and a `ConfigStore` of your own for other data.

## Define settings the user can edit

Define them in `setup()`, after `base.begin(cfg)`:

```cpp
static const SettingDef kSettings[] = {
    {.key = "api_key", .label = "API key", .kind = SettingKind::Secret},
    {.key = "units", .label = "Units", .kind = SettingKind::Choice, .def = "metric", .choices = "metric,imperial"},
    {.key = "city", .label = "City", .def = "Berlin", .hint = "a town", .maxLen = 40},
    {.key = "limit", .label = "Limit (C)", .kind = SettingKind::Number, .def = "21.5", .min = 5, .max = 35, .decimals = 1},
    {.key = "night_off", .label = "Off at night", .kind = SettingKind::Bool},
};
for (const SettingDef& d : kSettings) base.settings().add(d);
```

The page shows them in a **Settings** tab, which is there only when at least one is defined. The console lists them with `settings`, and `config get|set|list` accept their keys, so `config set limit 30` and `config set night_off true` work.

[`SettingDef`](../reference/api.md#settingdef) lists the fields and their defaults.

## Read a setting

```cpp
String city  = base.settings().get("city");         // the stored value or the default
double limit = base.settings().getFloat("limit");
bool off     = base.settings().getBool("night_off");
```

`getInt()`, `getFloat()` and `getBool()` need no parsing of your own, because a `Number` is stored in plain form and a `Bool` as `"true"` or `"false"`.

## React to a change

```cpp
base.settings().onChange([](const char* key) { LOG_I("setting %s changed", key); });
```

The callback runs on the loop task after a value changed. Do not log a secret's value there.

## Change a setting from code

On the loop task, call `set()` or `clear()`. From any other task, hand the change over with `queue()`.

## Store other data

Use your own `ConfigStore` instance and namespace:

```cpp
ConfigStore settings;
settings.begin("myapp");                  // NVS namespace, 15 characters max
int32_t n = settings.getInt("count", 0);  // default when the key is missing
settings.setInt("count", n + 1);
settings.setString("name", "kitchen");
settings.has("name");  settings.remove("name");  settings.erase();
```

Keep your keys out of `base.config()`, the library's own `espbase` namespace. `factory-reset` erases only that namespace, the settings defined with `base.settings()` included.
