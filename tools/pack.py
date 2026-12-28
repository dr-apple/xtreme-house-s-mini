# Nach jedem Bau: Firmware packen (firmware.ota.bin) und prüfen, ob sie sich auf dem Gerät noch selbst aktualisieren kann.
Import("env")  # noqa: F821
import gzip
from pathlib import Path

SPACE = 0xF8000  # bis hier reicht der Platz für Firmware und Update (ld/s-mini.flash.1m.ld)


def sectors(n):
    return (n + 4095) // 4096 * 4096


def pack(source, target, env):
    raw = Path(str(target[0])).read_bytes()
    data = gzip.compress(raw, 9, mtime=0)
    Path(str(target[0])).with_suffix(".ota.bin").write_bytes(data)
    # Der Updater zieht vom freien Platz einen Sektor ab (web_update.h)
    free = SPACE - sectors(len(raw)) - 4096 - sectors(len(data))
    print(f"Firmware {len(raw)}, gepackt {len(data)}, Reserve für das nächste Update {free} Byte")
    if raw[2] != 3:
        raise RuntimeError("Flash-Modus ist nicht dout")
    if free < 16384:
        raise RuntimeError("Firmware zu groß: Das Gerät könnte sich nicht mehr aktualisieren")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", pack)  # noqa: F821
