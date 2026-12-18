Import("env")

import re
from pathlib import Path


config_path = Path(env.subst("$PROJECT_DIR")) / "src" / "config.h"
if not config_path.is_file():
    raise RuntimeError("src/config.h is required for OTA uploads; copy config.h.example and configure it")

config = config_path.read_text(encoding="utf-8")


def find_string_macro(name):
    match = re.search(
        rf'^\s*#define\s+{name}\s+"([^"\\\r\n]+)"\s*(?://.*)?$',
        config,
        re.MULTILINE,
    )
    return match.group(1) if match else None


def read_string_macro(name):
    value = find_string_macro(name)
    if value is None:
        raise RuntimeError(f'{name} must be a quoted string in src/config.h')
    return value


host = read_string_macro("OTA_HOST")
password = read_string_macro("OTA_PASSWORD")
if password.startswith("CHANGE_ME") or len(password) < 16:
    raise RuntimeError("Set a unique OTA_PASSWORD of at least 16 characters in src/config.h")

upload_password = find_string_macro("OTA_UPLOAD_PASSWORD") or password
if upload_password.startswith("CHANGE_ME") or len(upload_password) < 16:
    raise RuntimeError("OTA upload password must be at least 16 characters in src/config.h")

env.Replace(UPLOAD_PORT=host)
env.Append(UPLOAD_FLAGS=[f"--auth={upload_password}"])
