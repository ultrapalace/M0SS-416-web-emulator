from pathlib import Path

vendor = Path("vendor")
out = Path("port/generated")
out.mkdir(exist_ok=True)
filenames = ["buttons.cpp", "rgb_led.cpp", "ccmap.cpp", "m0ssconfig.cpp",
             "sysexfileloader.cpp", "uservoicestore.cpp", "effect_platervbstereo.cpp"]
for filename in filenames:
    (out / filename).write_text((vendor / filename).read_text())

loader = out / "sysexfileloader.cpp"
source = loader.read_text().replace('unsigned nBank;', 'if (!strcmp(sBankName, ".") || !strcmp(sBankName, "..")) return;\n\tunsigned nBank;', 1)
loader.write_text(source)

for file in (vendor / "dexed").glob("*.cpp"):
    if file.name != "synth_dexed.cpp":
        (out / file.name).write_text(file.read_text())
assets = [(file, "/sysex/voice/" + file.name) for file in sorted((vendor / "banks").glob("*.syx"))]
assets += [(vendor / name, "/sd/" + name) for name in ("m0ss-config.txt", "m0ss-cc-map.txt")]
lines = []
for index, (file, _) in enumerate(assets):
    lines.append("static const unsigned char data%d[]={%s};" % (index, ",".join(map(str, file.read_bytes()))))
lines.append("static void install_assets(){")
for index, (_, path) in enumerate(assets):
    lines.append(f'    install("{path}",data{index},sizeof data{index});')
lines.append("}")
(out / "assets.h").write_text("\n".join(lines) + "\n")
