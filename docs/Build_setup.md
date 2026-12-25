# ESP32-NAT Router + — Build & Web UI Setup

The firmware builds with **PlatformIO** (`espressif32` / **ESP-IDF 6.1.1**) and uses Python's built-in standard library for Web UI packaging and local preview. **No Ruby, Jekyll, or Node.js dependencies are needed.**

## Prerequisites

- [Visual Studio Code](https://code.visualstudio.com/) + [PlatformIO IDE](https://platformio.org/install/ide?install=vscode) (or PlatformIO Core CLI)
- Python 3 (standard library only)

> **Important:** Make sure the repository path contains **no spaces** (ESP-IDF CMake rejects paths with spaces).

## Building and Flashing Firmware

1. Clone the repository:
   ```bash
   git clone https://github.com/gjroots/esp32_nat_router_plus.git
   cd esp32_nat_router_plus
   ```
2. Build and upload to your ESP32:
   ```bash
   pio run -t upload
   ```
3. Open serial monitor (`115200` baud):
   ```bash
   pio device monitor
   ```

### Build Scripts

- `pre_extra_script.py`: Runs automatically before each build to sync `version` from `platformio.ini` into `components/web_server/www/html/js/functions.js` and gzip the static assets into `components/web_server/www/output/gzip/`.
- `post_extra_script.py`: Runs after a successful build to copy binaries, generate the merged `0x0` full flash image (`esp32nat_Router+_full_v<version>_0x0.bin`), and package release `.zip` archives into `release/`.

## Developing the Web UI

All web UI source files are plain static HTML/CSS/JS inside `components/web_server/www/html/`:

- `index.html` (`Scan`), `settings.html`, `info.html`, `login.html`, `404.html`
- `main.css`, `dark.css`
- `js/functions.js`, `js/scan.js`, `js/settings.js`, `js/info.js`

### Preview Locally (without an ESP32)

Run the included Python dev server:

```bash
python3 components/web_server/www/dev_server.py
```

Then open `http://127.0.0.1:4000`.

### Re-pack Gzip Assets Manually (optional)

PlatformIO runs `pre_extra_script.py` automatically on every build, or you can run it directly via:

```bash
python3 pre_extra_script.py
```

## Credits

- [@martin-ger](https://github.com/martin-ger/esp32_nat_router) — Core ESP32 NAT Router firmware
- [@samdenty](https://github.com/samdenty/Wi-PWN) — UI design inspiration
