# ESP32-NAT Router +

This firmware turns an ESP32 into a lightweight Wi-Fi NAT router/extender with SoftAP + STA support, IPv4 NAPT throughput up to ~10–15 Mbps (2.4 GHz radio limit), and a responsive web UI.

## Acknowledgments

This project builds upon the works of *Martin-Ger's* [ESP32 NAT Router](https://github.com/martin-ger/esp32_nat_router) and *Sam Denty's* [Wi-PWN](https://github.com/samdenty/Wi-PWN) for the UI design. However, other sources have also provided inspiration and contributed to the development of this project, including:

- [@Kevin Wolfe](https://gitlab.com/kevinwolfe) (who provided OTA and other useful resources)
- [@nopnop2002](https://github.com/nopnop2002) (Cjson Doc and Examples)
- [@dchristl](https://github.com/dchristl) (whose work and ideas)

## Features

- Responsive web interface with Light and Dark mode
- Cookie-session `/login` page with brute-force lockout protection
- Setup-mode Captive Portal (auto-redirects to `/login` when uplink Wi-Fi is unconfigured)
- Wi-Fi AP scanning with channel congestion summary (Ch 1 / 6 / 11 recommendation)
- Port Forwarding management via Web UI (**Info** page) and serial CLI (`portmap`)
- Connected client list with one-click **Kick** (deauth) and MAC Filter (Allow / Deny list)
- AP **Hide SSID** toggle, custom AP IP, custom DNS (`1.1.1.1` fallback), and custom/random MAC addresses
- Configurable device hostname (`set_hostname`) and reconnect watchdog (`set_watchdog`)
- On-board indicator LED control & BOOT button menu
- OTA firmware updates via the Web UI
- WPA2-Enterprise STA support and Static STA IP support

## First Boot

Upon first boot, the ESP32 starts an open SoftAP named `ESP32_NAT_Router +`. Connect to it and open [http://192.168.4.1](http://192.168.4.1/) (when unconfigured, the setup captive portal automatically prompts/redirects to `/login`).

## Web Config Interface

Sign in on the `/login` page using the default credentials (`username`: `admin`, `password`: `123456789`). Change these in **Settings -> Admin Settings** after first login.

To configure the uplink Wi-Fi network:

1. Open **Scan** (`/`) to pick a Wi-Fi network (or enter SSID/Enterprise settings under **Settings -> STA Settings**).
2. Adjust **AP Settings** (SSID, Password, Hide AP SSID) and **Advance Settings** as needed.
3. Click **Save**.
4. Click the **Reboot** button (bottom-right) so NVS changes (AP/STA/MAC/Hostname/DNS) take effect.

> **Note:** Rebooting after saving Settings is required for wireless/network configuration changes to apply.

<!-- ![Scan](docs/images/scan.png)

![Settings](docs/images/settings.png)
![info](docs/images/info.png) -->

## Flashing the prebuilt binaries

- Download [latest release](https://github.com/gjroots/esp32_nat_router_plus/releases/latest)
  - Download `esp32nat_Router+_vX.X.X.zip` for multi-bin flash or OTA updates
  - Download `esp32nat_Router+_full_vX.X.X_0x0.zip` for single bin (merged, `0x0`)
- Install [esptool](https://github.com/espressif/esptool)

### First install / Reset (Terminal/CMD)

Please note that if your device was previously used for other projects, or if you want to reset all settings from a previous version, executing the following steps will erase stored settings.

Note: replace `X.X.X` with the respective version (e.g. `..._v1.2.0.bin`).

Unpack archive first and then execute:

Single bin method (merged, `0x0`):

```bash
esptool --chip esp32 write-flash 0x0 esp32nat_Router+_full_vX.X.X_0x0.bin
```

Multi bin method:

```bash
esptool --chip esp32 \
  --before default-reset --after hard-reset write-flash \
  -z --flash-mode dio --flash-freq 40m --flash-size detect \
  0x1000 bootloader.bin \
  0x8000 partitions.bin \
  0x10000 esp32nat_Router+_vX.X.X.bin
```

### Update from older version

If this project was already installed (no NVS data loss):

```bash
esptool --chip esp32 write-flash 0x10000 esp32nat_Router+_vX.X.X.bin
```

If any problem occurs, erase flash manually before flashing:

```bash
esptool --chip esp32 erase-flash
```

### OTA method

To perform an OTA update on the ESP32-NAT Router +:

1. Go to the **Info** page in the web interface of the router.
2. Click the **Update** button.
3. Select the desired app `.bin` file (`esp32nat_Router+_vX.X.X.bin`).

Please note that OTA only supports the app image (`esp32nat_Router+_vX.X.X.bin`). Updating with a full merged `0x0` image via OTA is not supported.

### Alternative way / Graphical (Windows only)

As an alternative you might use [Espressif's Flash Download Tools](https://www.espressif.com/en/support/download/other-tools).
Check the parameters and offsets as shown below (check the COM port for your environment):

![Single bin](docs/images/win_flash_full_bin.png)

or

![multiple bin's](docs/images/win_flash_multi_bin.png)

## Building the Binaries

To build from source, see [Build & Web UI Setup](docs/Build_setup.md).

## Advanced topics and configuration

For hardware controls, all Settings fields, and serial CLI commands, see [Advanced topics](docs/Advanced_topics.md).

## Misc

If you experience any issues or have any suggestions for new features, please feel free to open an issue.

## License

The software is released under the **MIT License**, which can be found in [LICENSE](LICENSE). Additionally, any third-party source files included in the software retain their own license headers.

## Screenshots

[<img src="docs/images/scan.png" alt="scan.png" width="700"/>](docs/images/scan.png)

[<img src="docs/images/settings.png" alt="settings.png" width="700" height="600"/>](docs/images/settings.png)

[<img src="docs/images/info.png" alt="info.png" width="700"/>](docs/images/info.png)
