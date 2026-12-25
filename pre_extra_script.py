import configparser
import gzip
import json
import os
import re
from pathlib import Path

os.environ["PYTHONDONTWRITEBYTECODE"] = "1"

try:
    Import("env")  # type: ignore[name-defined]
    PROJECT_DIR = Path(env["PROJECT_DIR"])
    VERSION = env.GetProjectConfig().get("extra_script_settings", "version")
except NameError:
    PROJECT_DIR = Path(__file__).resolve().parent
    _cfg = configparser.ConfigParser(inline_comment_prefixes=(";", "#"))
    _cfg.read(PROJECT_DIR / "platformio.ini", encoding="utf-8")
    VERSION = _cfg.get("extra_script_settings", "version").strip()

HTML_DIR = PROJECT_DIR / "components" / "web_server" / "www" / "html"
GZIP_DIR = PROJECT_DIR / "components" / "web_server" / "www" / "output" / "gzip"
MODTIME_FILE = PROJECT_DIR / ".pio" / "modtime_data.json"

WEB_ASSETS = {
    "index.html": "index.html.gz",
    "settings.html": "settings.html.gz",
    "info.html": "info.html.gz",
    "login.html": "login.html.gz",
    "404.html": "error_404.html.gz",
    "main.css": "main.css.gz",
    "dark.css": "dark.css.gz",
    "js/scan.js": "scan.js.gz",
    "js/settings.js": "settings.js.gz",
    "js/info.js": "info.js.gz",
    "js/functions.js": "functions.js.gz",
}


def update_version() -> None:
    """Keep version in functions.js synced with platformio.ini."""
    js_path = HTML_DIR / "js" / "functions.js"
    content = js_path.read_text(encoding="utf-8")
    pattern = r'version\s*=\s*"([\d.]+(?:_\w+)?)"'
    match = re.search(pattern, content)
    if not match or match.group(1) == VERSION:
        return
    js_path.write_text(re.sub(pattern, f'version="{VERSION}"', content, count=1), encoding="utf-8")
    print(f"New version released: {VERSION}")


def current_modtimes() -> dict:
    return {rel: (HTML_DIR / rel).stat().st_mtime for rel in WEB_ASSETS if (HTML_DIR / rel).exists()}


def gzip_web_pages() -> None:
    GZIP_DIR.mkdir(parents=True, exist_ok=True)
    for src_rel, gz_name in WEB_ASSETS.items():
        raw = (HTML_DIR / src_rel).read_bytes()
        (GZIP_DIR / gz_name).write_bytes(gzip.compress(raw, compresslevel=9, mtime=0))


def build_web_assets() -> None:
    update_version()
    modtimes = current_modtimes()

    try:
        cached = json.loads(MODTIME_FILE.read_text(encoding="utf-8")).get("modtimes")
    except (FileNotFoundError, json.JSONDecodeError, AttributeError):
        cached = None

    missing_gz = any(not (GZIP_DIR / gz).exists() for gz in WEB_ASSETS.values())
    if cached != modtimes or missing_gz:
        gzip_web_pages()
        MODTIME_FILE.parent.mkdir(parents=True, exist_ok=True)
        MODTIME_FILE.write_text(json.dumps({"modtimes": modtimes}), encoding="utf-8")
        print("Web assets gzipped into components/web_server/www/output/gzip/")


if __name__ == "__main__":
    print(
        "\033[94m╔═╗┌─┐┌─┐   ╔╗╔┌─┐┌┬┐ ╦═╗┌─┐┬ ┬┌┬┐┌─┐┬─┐ _|_\n"
        "║╣ └─┐├─┘32─║║║├─┤ │  ╠╦╝│ ││ │ │ ├┤ ├┬┘  |  \n"
        "╚═╝└─┘┴     ╝╚╝┴ ┴ ┴  ╩╚═└─┘└─┘ ┴ └─┘┴└─\033[0m\n"
    )
    build_web_assets()
else:
    build_web_assets()
