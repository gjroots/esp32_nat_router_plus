# ESP32-NAT Router + Web UI

Plain static HTML, CSS, and JavaScript — no Jekyll, Ruby, or external build tools required.

## Directory Layout

- `html/` — Static web UI source (`index.html`, `settings.html`, `info.html`, `404.html`, `main.css`, `dark.css`, `js/*.js`, and mock `*.json` files for local preview).
- `output/gzip/` — Gzipped assets embedded into firmware by PlatformIO / ESP-IDF.
- `dev_server.py` — Local Python dev server mapping `/settings`, `/info`, and `/data/*.json` to `html/`.

## Usage

- **Local preview** (http://127.0.0.1:4000): `python3 components/web_server/www/dev_server.py` (or `make serve-web`).
- **Manual gzip rebuild**: `python3 pre_extra_script.py` (or `make web`; runs automatically on PlatformIO build).
