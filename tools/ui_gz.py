# Vor jedem Bau: Weboberfläche aus xtreme-house-core und src/ui.h zusammensetzen und gepackt als ui_gz.h ablegen.
# Der Sonoff Mini hat nur 1 MB Flash. Ungepackt wäre neben der laufenden Firmware kein Platz mehr für ein Update.
Import("env")  # noqa: F821
import gzip
import re
from pathlib import Path

build = Path(env.subst("$BUILD_DIR"))  # noqa: F821
core = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV")) / "xtreme-house-core/src/web_ui.h"  # noqa: F821
text = core.read_text() + Path(env.subst("$PROJECT_SRC_DIR/ui.h")).read_text()  # noqa: F821

parts = dict(re.findall(r'static const char (XH_P_\w+)\[\] PROGMEM = R"HTML\((.*?)\)HTML"', text, re.S))
parts.update(re.findall(r'static const char (XH_P_\w+)\[\] PROGMEM = "([^"\\]*)"', text))
order = re.search(r"#define XH_UI_PARTS_INIT\(T, E, L, D\) \{(.*?)\} \}", text, re.S).group(1)
names = {"T": "XH_P_TITLE", "E": "XH_P_HEADEXTRA", "L": "XH_P_LOGO", "D": "XH_P_DEVJS"}
order = [names.get(n, n) for n in re.findall(r"\{(\w+), sizeof", order)]
assert len(order) == 9, order
page = "".join(parts[n] for n in order).encode()
data = gzip.compress(page, 9, mtime=0)

build.mkdir(parents=True, exist_ok=True)
(build / "ui.html").write_bytes(page)
header = "#pragma once\nstatic const uint8_t UI_GZ[] PROGMEM = {" + ",".join(map(str, data)) + "};\n"
out = build / "ui_gz.h"
if not out.exists() or out.read_text() != header:
    out.write_text(header)
env.Append(CPPPATH=[str(build)])  # noqa: F821
print(f"Weboberfläche: {len(page)} -> {len(data)} Byte")
