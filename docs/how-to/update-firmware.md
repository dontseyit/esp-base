# How to update the firmware

A device on esp-base takes new firmware over USB, espota, the browser or curl. The network paths need a partition table with two app slots, see [How to choose a partition table](choose-a-partition-table.md).

## Send the firmware

| Path | How |
| --- | --- |
| USB | `pio run -t upload` |
| espota | In `platformio.ini`: `upload_protocol = espota` and `upload_port = my-device.local`. Add `upload_flags = --auth=<password>` if `cfg.otaPassword` is set. |
| Browser | **Update** tab, choose `.pio/build/<env>/firmware.bin`, press **Upload & flash** |
| curl | `curl -u admin:<password> -F "firmware=@.pio/build/esp32/firmware.bin" http://my-device.local/update`. Add `--digest` when a console password is set. |

Browser and curl uploads take the console password when one is set, otherwise `cfg.otaPassword`. A wrong password is rejected before anything is written.

The device writes the other app slot, verifies the image and reboots into it.

## Let the trial finish

The new firmware boots on trial. If it resets within `cfg.otaTrialMs` (30 s by default), whether from a crash, a watchdog or a power cut, the bootloader goes back to the previous firmware. The log says so on the next boot.

To end the trial early and keep the new firmware, run `reboot` from the console or call `base.reboot()`.

## If it fails

The [Troubleshooting](../reference/troubleshooting.md#firmware-updates) table covers a full slot, a rollback, a missing **Update** tab and espota not finding the device.
