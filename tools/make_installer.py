"""Makes the web installer and the downloadable firmware files from finished builds.

    pio run -e <board>              # for each board
    pio run -e <board> -t buildfs
    python tools/make_installer.py [--tag v0.2.0-alpha.1]

dist/site/   the install page, for GitHub Pages (or a local web server)
dist/files/  one complete image per board, to write at address 0x0
dist/release-notes.md  the text of the GitHub release

A version with a "-" in it, such as 0.2.0-alpha.1, is marked as an early one: only then
is the text between <!--early--> and <!--/early--> kept.

With --tag, stops if the tag doesn't match include/Version.h.
"""
import argparse, csv, json, os, pathlib, re, shutil, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = "https://github.com/yogihybo/DCC-EX-CYD"
PAGE = "https://yogihybo.github.io/DCC-EX-CYD/"
BOARDS = {"esp32-2432S028R": "2.8-CYD", "ESP32-32E-3_5in-LCD": "3.5"}
FLASH_SIZE = 0x400000


def version():
    text = (ROOT / "include/Version.h").read_text(encoding="utf8")
    name = re.search(r'T3_VERSION_NAME\[\]\s*=\s*"([^"]+)"', text)[1]
    number = ".".join(re.search(rf"T3_VERSION_{p}\s*=\s*(\d+)", text)[1] for p in ("MAJOR", "MINOR", "PATCH"))
    if name.split("-")[0] != number:
        sys.exit(f"Version.h disagrees with itself: {name} and {number}")
    return name


def fill(source, name):
    text = (ROOT / "installer" / source).read_text(encoding="utf8")
    text = re.sub(r"<!--early-->\n?(.*?)<!--/early-->\n?", r"\1" if "-" in name else "", text, flags=re.S)
    for key, value in (("VERSION", name), ("REPO", REPO), ("RELEASES", REPO + "/releases"), ("PAGE", PAGE)):
        text = text.replace("{{" + key + "}}", value)
    return text


def partitions():
    rows = [r for r in csv.reader((ROOT / "partitions.csv").open()) if r and not r[0].startswith("#")]
    return {r[0].strip(): (int(r[3], 0), int(r[4], 0)) for r in rows}


def main():
    args = argparse.ArgumentParser()
    args.add_argument("--tag")
    tag = args.parse_args().tag
    name = version()
    if tag and tag != "v" + name:
        sys.exit(f"The tag is {tag} but include/Version.h says {name}")

    core = pathlib.Path(os.environ.get("PLATFORMIO_CORE_DIR", pathlib.Path.home() / ".platformio"))
    boot_app0 = core / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    table = partitions()
    dist = ROOT / "dist"
    shutil.rmtree(dist, ignore_errors=True)
    site, files = dist / "site", dist / "files"
    files.mkdir(parents=True)

    for env, short in BOARDS.items():
        build = ROOT / ".pio/build" / env
        parts = [
            (0x1000, build / "bootloader.bin", 0x8000 - 0x1000),
            (0x8000, build / "partitions.bin", 0x1000),
            (table["otadata"][0], boot_app0, table["otadata"][1]),
            (table["app0"][0], build / "firmware.bin", table["app0"][1]),
            (table["website"][0], build / "littlefs.bin", table["website"][1]),
        ]
        out = site / "firmware" / env
        out.mkdir(parents=True)
        image = bytearray(b"\xff" * FLASH_SIZE)
        for offset, path, room in parts:
            data = path.read_bytes()
            if len(data) > room:
                sys.exit(f"{env}: {path.name} is {len(data)} bytes, more than the {room} it has")
            image[offset:offset + len(data)] = data
            shutil.copy(path, out)
        # The settings partition (config) is left out, so updating keeps it
        (site / f"manifest-{env}.json").write_text(json.dumps({
            "name": "DCC-EX-CYD" + (" (alpha)" if "alpha" in name else ""), "version": name, "new_install_prompt_erase": True,
            "builds": [{"chipFamily": "ESP32", "parts": [
                {"path": f"firmware/{env}/{path.name}", "offset": offset} for offset, path, _ in parts]}],
        }, indent=2))
        (files / f"DCC-EX-CYD-{name}-{short}.bin").write_bytes(image)

    (site / "index.html").write_text(fill("index.html", name), encoding="utf8")
    (dist / "release-notes.md").write_text(fill("release-notes.md", name), encoding="utf8")
    shutil.copy(ROOT / "docs/img/screen_loco_cyd.webp", site / "cyd.webp")
    shutil.copy(ROOT / "docs/img/screen_loco.webp", site / "big.webp")
    print(f"Made dist/ for {name}")


main()
