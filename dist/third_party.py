#!/usr/bin/env python3
"""dist/THIRD-PARTY.txt, the licences in full, made from the texts that come with what the plugin is built from (28 Dec 2026).

  dist/third_party.py JUCE_DIR            writes it again (JUCE or the firmware changed)
  dist/third_party.py JUCE_DIR --check    says whether it is still theirs (the workflow's Linux job): 1 when not

What is listed is what the plugin's code holds: JUCE's modules CMakeLists.txt links (JUCE.spdx.json has every part JUCE brings, with its version), the firmware the core is
built from (core/lbcore.c), the letters. Not in it: ASIO, AAX, LV2, Oboe, Box2D, QuickJS, OpenGL: JUCE carries them, this plugin is built without."""
import json, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "dist" / "THIRD-PARTY.txt"
M = "modules/"
# JUCE's own list: name there -> the file of its licence, what it does here
IN_JUCE = [
    ("VST3 SDK", M + "juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt", "the VST3 format"),
    ("AudioUnitSDK", M + "juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt", "the AU format, on a Mac"),
    ("zlib", M + "juce_core/zip/zlib/LICENSE", ""),
    ("libpng", M + "juce_graphics/image_formats/pnglib/LICENSE", ""),
    ("jpeglib", M + "juce_graphics/image_formats/jpglib/README", ""),
    ("libwebp", M + "juce_graphics/image_formats/libwebp/COPYING", ""),
    ("HarfBuzz", M + "juce_graphics/fonts/harfbuzz/COPYING", ""),
    ("SheenBidi", M + "juce_graphics/unicode/sheenbidi/LICENSE", ""),
    ("LunaSVG", M + "juce_graphics/drawables/lunasvg/LICENSE", ""),
    ("PlutoVG", M + "juce_graphics/drawables/lunasvg/plutovg/LICENSE", ""),
    ("FLAC", M + "juce_audio_formats/codecs/flac/Flac Licence.txt", ""),
    ("libogg", M + "juce_audio_formats/codecs/ogg/COPYING", ""),
    ("libvorbis", M + "juce_audio_formats/codecs/vorbis/COPYING", ""),
    ("Opus", M + "juce_audio_formats/codecs/opus/opus/COPYING", ""),
    ("opusfile", M + "juce_audio_formats/codecs/opus/opusfile/COPYING", ""),
    ("libopusenc", M + "juce_audio_formats/codecs/opus/libopusenc/COPYING", ""),
]
SAYS = {"jpeglib": "This software is based in part on the work of the Independent JPEG Group."}


def read(p):
    if not p.is_file():
        sys.exit(f"third_party: {p} is not there")
    t = p.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n").replace("\r", "\n").replace("\f", "\n").replace("\ufffd", "(c)")
    return "\n".join(x.rstrip() for x in t.expandtabs(8).split("\n")).strip("\n")


def made(juce):
    spdx = {p["name"]: p for p in json.loads((juce / "JUCE.spdx.json").read_text(encoding="utf-8"))["packages"]}
    fw = ROOT / "firmware"
    texts, order, out = {}, [], []

    def licence(key, text):              # (a text two parts share is printed once, at the end)
        if text not in texts:
            texts[text] = key
            order.append(text)
        return texts[text]

    apache = read(juce / IN_JUCE[1][1])
    licence("APACHE LICENSE 2.0", apache)
    licence("MOZILLA PUBLIC LICENSE 2.0", read(fw / "LICENSE"))

    def part(title, who, text, shared=None):
        out.extend(["", "-" * 100, title, "-" * 100, ""])
        if who:
            out.extend([who, ""])
        out.append(f"Under the {shared}, at the end of this file." if shared else text)

    out += ["LOAF BREAKER VST, by FLEXOR: what it is made of, and each part's licence", "",
            "https://github.com/FLEXOR-R/loaf-breaker-vst holds the source of the plugin, https://github.com/FLEXOR-R/loaf-breaker that of the FM-1's",
            "firmware inside it."]
    part("LOAF BREAKER, the FM-1's firmware",
         "By FLEXOR, after CHOPPAH by Laurens Profittlich (https://github.com/profikid/fm1-break-choppah).\nIts source, as it is inside this plugin: https://github.com/FLEXOR-R/loaf-breaker",
         "", texts[read(fw / "LICENSE")])
    part("fm1-base", "By Charles Vestal and the fm1-base contributors, with code by Leo Kuroshita (Felucca, felucca-bsp).\nhttps://github.com/charlesvestal/fm1-base, "
         "https://github.com/hugelton/felucca-bsp", "", licence("MOZILLA PUBLIC LICENSE 2.0", read(fw / "base" / "LICENSE")))
    v = spdx["JUCE"]["versionInfo"]
    part(f"JUCE {v}", "Copyright (c) Raw Material Software Limited. https://juce.com\nJUCE's modules come under two licences, the AGPLv3 (https://www.gnu.org/licenses/agpl-3.0.en.html)\n"
         "and the JUCE 9 licence (https://juce.com/legal/juce-9-licence/). What follows, down to libopusenc, comes with JUCE.", "")
    out.pop()
    for name, file, what in IN_JUCE:
        p = spdx.get(name) or sys.exit(f"third_party: JUCE has no {name} any more")
        t = read(juce / file)
        if name == "jpeglib":
            t = t[t.index("LEGAL ISSUES\n============"):t.index("\nREFERENCES\n==========")].strip("\n")
        head = f"{name} {p['versionInfo']}" + (f": {what}" if what else "")
        shared = texts.get(t)
        part(head, SAYS.get(name), t, shared)
    part("MinGW-w64: the core for Windows", None, read(ROOT / "dist" / "mingw-w64.txt"))
    part("Barlow Condensed: the window's letters", None, read(ROOT / "plugin" / "Resources" / "OFL-BarlowCondensed.txt"))
    ofl = read(fw / "base" / "assets" / "fonts" / "Barlow-OFL.txt")
    part("Barlow Semi Condensed: the letters of the FM-1's screen", None, ofl)
    for t in order:
        out += ["", "=" * 100, texts[t], "=" * 100, "", t]
    return "\n".join(out) + "\n"


if len(sys.argv) < 2:
    sys.exit(__doc__)
now = made(Path(sys.argv[1]))
if "--check" in sys.argv:
    if OUT.read_text(encoding="utf-8").replace("\r\n", "\n") != now:
        sys.exit("dist/THIRD-PARTY.txt isn't what JUCE and the firmware say any more: dist/third_party.py JUCE_DIR writes it again")
    print("THIRD-PARTY.txt: every licence as it came")
else:
    OUT.write_text(now, encoding="utf-8", newline="\n")
    print(f"{OUT}: {len(now)} bytes")
