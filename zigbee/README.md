# Inspire GDANSK on nRF52840

The nRF52840 controls the ceiling lights directly, without an ESP32. ESPHome handles startup and USB. The `inspire_tx` component registers two Zigbee lights with ZBOSS using the On/Off, Level Control and Color Control clusters.

| Room | Light endpoint | Analog Output endpoint | Home Assistant buttons |
|---|---|---|---|
| Cellier | 1 | 3 | Default, Moon, Cycle, Centre |
| Dressing | 2 | 4 | Default, Moon, Cycle, Centre |

## Configure the two lights

Edit [inspire-zigbee.yaml](inspire-zigbee.yaml) and rebuild. The order in `inspire_tx.lamps` determines the endpoints. These settings apply to the Inspire radio independently of the Zigbee network channel.

| Parameter | Usage |
|---|---|
| `name` | Edit the `first_name` and `second_name` substitutions. Choose two names that remain distinct after conversion to lowercase ASCII. |
| `channel` or `frequency` | Set exactly one. Channel 7 corresponds to `2407 MHz`. The frequency is 2400 MHz plus the integer channel, from 0 to 83. |
| `address` | Five-byte hardware address, such as `"4E22C32B40"`. Stored frames remain unchanged. |
| `remote_id` | Four-byte identifier selecting the remote's frames. Cellier uses `"C0D786D0"` and Dressing uses `"70145359"`. |

A new remote requires all ten frames in [alex_remotes_frames.h](../nRF52840/src/protocols/alex_remotes_frames.h). The component disables transmission at startup if any command is missing.

With the default build paths, ESPHome generates the matching converter at `.esphome/build/inspire-zigbee/inspire-duo.mjs` relative to the YAML directory. After renaming a light, install this generated converter in Zigbee2MQTT and check Home Assistant automations that reference the previous names.

## Installation

To build outside this repository, copy only [inspire-zigbee.yaml](inspire-zigbee.yaml) into your ESPHome directory. ESPHome retrieves `inspire_tx`, the radio files and the converter template from the `main` branch of [Minims/Inspire_Gateway](https://github.com/Minims/Inspire_Gateway). The first build requires access to GitHub. To test local changes inside the repository, replace the `external_components` block with `external_components: [{source: components}]`.

1. Install [inspire-duo.mjs](inspire-duo.mjs) as a [Zigbee2MQTT external converter](https://www.zigbee2mqtt.io/advanced/more/external_converters.html) in the data directory's `external_converters` folder. External JavaScript loading must be enabled in Zigbee2MQTT. Check that the converter loads at startup.
2. On a nice!nano with the Adafruit S140 v6 bootloader, copy the UF2 file to the bootloader volume after a double reset. If only a serial port appears, use the ESPHome upload command below.
3. For initial pairing, enable joining. For an already paired gateway, update the converter, update the firmware, then run a Zigbee2MQTT interview. The manufacturer is `Inspire` and the model is `GDANSK`. The converter also recognizes the previous `Inspire-Duo` model.
4. Check that Home Assistant exposes two lights and eight buttons. Test each room's on/off controls first, then one slider at a time.

To rebuild and upload from the repository root with ESPHome 2026.12.0 or later, adjust the USB port and run the following commands.

```sh
esphome compile zigbee/inspire-zigbee.yaml
esphome upload zigbee/inspire-zigbee.yaml --device /dev/cu.usbmodem1101
```

To return to the C6 setup, reload the Arduino firmware from the `nRF52840` directory through the bootloader.

## Command behavior

Displayed values represent requested settings. The Inspire radio provides no state feedback. Captured frames adjust each axis through successive button presses. The firmware assumes **10 intervals** and a range of **153 to 370 mireds** (approximately 2700 to 6500 K). These assumptions still need physical calibration on both ceiling lights. Constants are in [commands.h](components/inspire_tx/commands.h). Both remotes use `40 E0 28 A6 B3 65 0A FC` to increase brightness and `66 0C 7F 15 4A B2 29 29` to decrease it.

Startup does not transmit Inspire commands. On the first adjustment of each axis, the firmware sends ten presses toward the nearest end stop, then moves back to the requested setting. Allow approximately 7 to 10 seconds per axis for this calibration, including a visible move to the extreme. Subsequent adjustments use the estimated difference. Moving a slider again replaces the previous target. Turning a light off or pressing a button cancels pending adjustments for that room and invalidates the estimate. After using a physical remote, turn the light off and on through Zigbee, then adjust the sliders again.

Buttons write to the Analog Output cluster's `presentValue` attribute. Codes 5, 6, 7 and 8 select Default, Moon, Cycle and Centre. Codes 1 through 4 remain available for testing brightness up, brightness down, warmer and colder. Code 0 is neutral. Existing entity identifiers retain their original spelling, including `defaut`, `lune` and `centre`.

The `cellier_centre` frame was reconstructed from the Dressing Centre button and the nine commands shared by both remotes. Its operation still needs verification on the Cellier ceiling light.

The converter lets Zigbee2MQTT track requested settings without configuring periodic brightness or color temperature reports. The nRF rejected brightness reporting configuration during testing. A `last_seen` update indicates Zigbee communication and does not confirm that a light received a command.

The firmware keeps the P0.15 user LED off. On [some nice!nano clones](https://revspace.nl/NRF52840), the blue LED flashes rapidly or irregularly when powered by USB without a battery. If it is connected to the charger, firmware cannot turn it off.

The nRF52840 shares its radio through MPSL. One press requests 150 normal-priority slots of up to 2.5 ms each. Within a group of 25 frames, starts are spaced 3.40625 ms apart on average. Five gaps of at least 7.7 ms give Zigbee time for a frame and an acknowledgement. The resulting burst lasts about 544 ms, followed by a 150 ms pause. This schedule needs validation on both lights under Zigbee traffic.

The USB log prints `Sent 150 frames` for a completed burst. A request can be retried twice before the first data transmission starts. An interrupted partial transmission invalidates the affected axis estimate. The log does not confirm reception by the light.
