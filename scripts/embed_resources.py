import gzip
import hashlib
import json
import os
import subprocess
from pathlib import Path

from SCons.Script import Import

Import("env")


RESOURCE_NAMES = {
    "favicon.svg": "faviconSvg",
    "index.html": "indexHtml",
    "script.js": "scriptJs",
    "styles.css": "stylesCss",
}


def get_cpp_define(name, default):
    defines = env.get("CPPDEFINES", [])
    for item in defines:
        if isinstance(item, tuple) and len(item) == 2 and item[0] == name:
            value = item[1]
            if isinstance(value, str):
                return value.strip('\\"')
            return str(value)
        if item == name:
            return default
    return default


def ensure_frontend_build(frontend_dir, dist_dir):
    npm_command = "npm.cmd" if os.name == "nt" else "npm"
    if not (frontend_dir / "node_modules").exists():
        subprocess.run([npm_command, "install"], cwd=frontend_dir, check=True)

    subprocess.run([npm_command, "run", "build"], cwd=frontend_dir, check=True)


def substitute_placeholders(content, placeholders):
    for key, value in placeholders.items():
        content = content.replace(f"__{key}__", value)
    return content


def to_header_array(binary_content):
    return ", ".join(f"0x{byte:02x}" for byte in binary_content)


def content_tag(binary_content):
    """ETag of a page: changes together with its content, so a browser never shows a stale one."""
    return hashlib.sha256(binary_content).hexdigest()[:16]


def transform_resource_content(resource_path, binary_content, placeholders):
    if resource_path.suffix not in {".html", ".js", ".css", ".svg"}:
        return binary_content

    text_content = binary_content.decode("utf-8")
    substituted = substitute_placeholders(text_content, placeholders).encode("utf-8")
    return gzip.compress(substituted, mtime=0)


def load_demo_presets(demo_dir):
    """Factory presets: resources/demo/manifest.json lists id + name, sources come from <id>.lux."""
    manifest_path = demo_dir / "manifest.json"
    if not manifest_path.exists():
        return []
    presets = []
    for entry in json.loads(manifest_path.read_text(encoding="utf-8")):
        source = (demo_dir / f"{entry['id']}.lux").read_text(encoding="utf-8").strip() + "\n"
        if ')LUX"' in source:
            raise RuntimeError(f"demo {entry['id']} contains the raw-string terminator")
        presets.append((entry["id"], entry["name"], source))
    return presets


def write_header(output_file, dist_dir, placeholders, demo_presets=()):
    output_file.parent.mkdir(parents=True, exist_ok=True)

    with output_file.open("w", encoding="utf-8") as header:
        header.write("#pragma once\n\n")
        header.write("#include <Arduino.h>\n")
        header.write("#include <stddef.h>\n\n")

        for resource_name, variable_name in RESOURCE_NAMES.items():
            resource_path = dist_dir / resource_name
            binary_content = resource_path.read_bytes()
            binary_content = transform_resource_content(resource_path, binary_content, placeholders)

            header.write(f"const uint8_t {variable_name}[] PROGMEM = {{{to_header_array(binary_content)}}};\n")
            header.write(f"const size_t {variable_name}_len = {len(binary_content)};\n")
            header.write(f'const char {variable_name}_tag[] = "\\"{content_tag(binary_content)}\\"";\n\n')

        # Factory presets seeded into LittleFS on first boot (see seedFactoryPresets in main.cpp).
        header.write("struct EmbeddedDemoPreset {\n  const char* id;\n  const char* name;\n  const char* source;\n};\n\n")
        header.write("const EmbeddedDemoPreset kDemoPresets[] = {\n")
        for preset_id, preset_name, source in demo_presets:
            header.write(f'  {{"{preset_id}", "{preset_name}", R"LUX({source})LUX"}},\n')
        header.write("};\n")
        header.write(f"const size_t kDemoPresetCount = {len(demo_presets)};\n")


def main():
    # A product built on this engine keeps it in a folder of its own and says where:
    # custom_engine_dir in platformio.ini. The page comes from the engine, the pictures and
    # the header with all of it belong to the product.
    project_dir = Path(env["PROJECT_DIR"])
    engine_dir = project_dir / env.GetProjectOption("custom_engine_dir", ".")
    frontend_dir = engine_dir / "frontend"
    dist_dir = engine_dir / "resources" / "dist"
    output_file = project_dir / "include" / "embedded_resources.h"

    placeholders = {
        "VERSION": get_cpp_define("APP_VERSION", "0.0.0-local"),
        "CHANNEL": get_cpp_define("APP_CHANNEL", "local"),
        "BOARD": get_cpp_define("APP_BOARD", "unknown-board"),
        "HARDWARE_TYPE": get_cpp_define("APP_HARDWARE_TYPE", "unknown-hardware"),
        "PRODUCT_TITLE": env.GetProjectOption("custom_product_title", "MYLAMP"),
        "PRODUCT_HOST": env.GetProjectOption("custom_product_host", "mylamp"),
        "CANVAS_COLUMNS": env.GetProjectOption("custom_canvas_columns", "32"),
        "CANVAS_ROWS": env.GetProjectOption("custom_canvas_rows", "16"),
        "CANVAS_IS_ROUND": env.GetProjectOption("custom_canvas_is_round", "yes"),
    }

    ensure_frontend_build(frontend_dir, dist_dir)
    demo_presets = load_demo_presets(project_dir / "resources" / "demo")
    write_header(output_file, dist_dir, placeholders, demo_presets)
    print(f"Embedded frontend resources generated at {output_file} ({len(demo_presets)} demo presets)")


main()
