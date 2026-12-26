#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The built plugins, how to install them, and the licences, as one zip:  plugin/package.py BUILD_DIR VERSION SYSTEM C_DIR JUCE OUT_DIR"""
import os
import sys
import zipfile
from pathlib import Path

build, version, system, cdir, juce, out = Path(sys.argv[1]), sys.argv[2], sys.argv[3], Path(sys.argv[4]), Path(sys.argv[5]), Path(sys.argv[6])
root = Path(__file__).resolve().parent.parent
HOW = {
    "macOS": """1. Copy  FM 101.vst3       to  /Library/Audio/Plug-Ins/VST3
   Copy  FM 101.component  to  /Library/Audio/Plug-Ins/Components      (the AU: Logic, GarageBand)
   In the Finder: Go > Go to Folder, and paste the path.
2. It isn't signed with a paid Apple certificate, so macOS blocks it until you allow it. Open Terminal and paste:
     sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/FM 101.vst3" "/Library/Audio/Plug-Ins/Components/FM 101.component"
3. Start your DAW again and let it look for new plugins. macOS 11 or later, Apple Silicon and Intel.""",
    "Windows": """1. Copy the folder  FM 101.vst3  to  C:\\Program Files\\Common Files\\VST3
2. Start your DAW again and let it look for new plugins. 64-bit Windows 10 or later.""",
    "Linux": """1. Copy the folder  FM 101.vst3  to  ~/.vst3
2. Start your DAW again and let it look for new plugins. 64-bit (x86-64).""",
}[system]
README = f"""FM 101 {version} for {system}

{HOW}

It is an instrument called FM 101 (BestChickCorea). The window is the FM-1: the same screen, knobs, buttons and lessons.
  Shift + a button or knob     SEL held with it
  Right-click a button         keeps it down
  Lessons and Ear Trainer      SEL + HOME
  Automation                   every control of the sound and the rhythm generator, by name
What you save with SAVE is kept inside your DAW's project.
The rhythm generator has its own tempo: it doesn't follow the DAW's yet.

Guide: https://bestchickcorea.github.io/fm-101/manual/
Source: https://github.com/BestChickCorea/fm-101 (plugin/). FM 101 is MPL-2.0; with JUCE inside, these plugins are AGPL-3.0: see licences.
Unofficial: not made or endorsed by M-VAVE. No warranty.
"""
files = {
    "LICENSE-fm-101.txt": root / "LICENSE", "AGPL-3.0.txt": root / "plugin/licences/AGPL-3.0.txt", "LICENSE-fm1-base.txt": root / "base/LICENSE",
    "NOTICE-fm1-base.txt": root / "base/NOTICE", "LICENSE-Barlow-font.txt": root / "base/assets/fonts/Barlow-OFL.txt", "LICENSE-JUCE.md": juce / "LICENSE.md",
    "LICENSE-VST3-SDK.txt": next(juce.glob("modules/juce_audio_processors*/format_types/VST3_SDK/LICENSE.txt")), "LICENSE-wabt.txt": cdir / "LICENSE-wabt.txt",
}
if system == "macOS":
    files["LICENSE-AudioUnitSDK.txt"] = juce / "modules/juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt"
top = f"FM-101-{version}-{system}"
out.mkdir(parents=True, exist_ok=True)
made = [p for k in ("VST3/FM 101.vst3", "AU/FM 101.component") for p in build.glob(f"FM101_artefacts/**/{k}")]
if len(made) != (2 if system == "macOS" else 1):
    sys.exit(f"found {made}")
with zipfile.ZipFile(out / f"{top}.zip", "w", zipfile.ZIP_DEFLATED) as z:
    def add(path, name):
        i = zipfile.ZipInfo.from_file(path, name)
        i.compress_type = zipfile.ZIP_DEFLATED
        i.external_attr = ((0o100755 if os.access(path, os.X_OK) and path.suffix not in (".json", ".plist", ".txt") else 0o100644) << 16)
        z.writestr(i, path.read_bytes())
    for p in made:
        for f in sorted(p.rglob("*")):
            if f.is_file() and f.suffix not in (".pdb", ".lib", ".exp"):
                add(f, f"{top}/{p.name}/{f.relative_to(p).as_posix()}")
    for n, f in files.items():
        z.writestr(f"{top}/licences/{n}", f.read_bytes())
    z.writestr(f"{top}/Read me.txt", README.replace("\n", "\r\n") if system == "Windows" else README)
print(f"{top}.zip", (out / f"{top}.zip").stat().st_size // 1024, "KB")
