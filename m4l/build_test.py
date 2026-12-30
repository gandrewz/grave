"""Writes "GRAVE Test.amxd": stereo in -> gen~ -> stereo out, with one Output knob.
Its only job is to prove that a generated file opens in Grave's Live, and that gen~ code runs there."""
import json, struct, sys
APPV = {"major": 8, "minor": 5, "revision": 5, "architecture": "x64", "modernui": 1}
INK, SILVER, GROUND = [.894, .902, .918, 1.], [.58, .60, .64, 1.], [.09, .094, .106, 1.]
CODE = """Param output(0);
History g(1);
target = dbtoa(clamp(output, -70, 6));
n = mix(target, g, 0.9995);
g = n;
out1 = in1 * n;
out2 = in2 * n;"""

def patcher(boxes, lines, ns="box", **extra):
    return {"fileversion": 1, "appversion": APPV, "classnamespace": ns, "rect": [80., 90., 640., 420.], "bglocked": 0,
            "gridonopen": 1, "gridsize": [15., 15.], "boxes": [{"box": b} for b in boxes],
            "lines": [{"patchline": {"source": list(a), "destination": list(b)}} for a, b in lines], **extra}
def obj(i, text, x, y, ins, outs, types, **k):
    return {"id": i, "maxclass": "newobj", "text": text, "numinlets": ins, "numoutlets": outs, "outlettype": types, "patching_rect": [x, y, 120., 22.], **k}

gen = patcher([
    obj("in1", "in 1", 40., 30., 0, 1, [""]), obj("in2", "in 2", 240., 30., 0, 1, [""]),
    {"id": "code", "maxclass": "codebox", "code": CODE.replace("\n", "\r\n"), "numinlets": 2, "numoutlets": 2, "outlettype": ["", ""],
     "fontname": "Arial", "fontsize": 12., "patching_rect": [40., 70., 420., 200.]},
    obj("out1", "out 1", 40., 300., 1, 0, []), obj("out2", "out 2", 240., 300., 1, 0, [])],
    [(("in1", 0), ("code", 0)), (("in2", 0), ("code", 1)), (("code", 0), ("out1", 0)), (("code", 1), ("out2", 0))], ns="dsp.gen")

def words(i, text, y, h, size, font, colour):
    return {"id": i, "maxclass": "comment", "text": text, "numinlets": 1, "numoutlets": 0, "patching_rect": [330., y + 40, 200., h],
            "presentation": 1, "presentation_rect": [14., y, 150., h], "fontname": font, "fontsize": size, "textcolor": colour}
device = patcher([
    {"id": "bg", "maxclass": "panel", "numinlets": 1, "numoutlets": 0, "mode": 0, "bgcolor": GROUND, "border": 0, "background": 1, "ignoreclick": 1,
     "patching_rect": [330., 180., 60., 40.], "presentation": 1, "presentation_rect": [0., 0., 240., 169.]},
    words("title", "GRAVE", 20., 44., 34., "Times New Roman", INK), words("sub", "Test 1", 66., 20., 12., "Arial", SILVER),
    {"id": "knob", "maxclass": "live.dial", "varname": "output", "numinlets": 1, "numoutlets": 2, "outlettype": ["", "float"], "parameter_enable": 1,
     "patching_rect": [200., 40., 50., 48.], "presentation": 1, "presentation_rect": [172., 54., 50., 48.], "textcolor": INK, "activeneedlecolor": INK, "activedialcolor": SILVER,
     "saved_attribute_attributes": {"valueof": {"parameter_longname": "Output", "parameter_shortname": "Output", "parameter_type": 0,
        "parameter_mmin": -24., "parameter_mmax": 6., "parameter_initial_enable": 1, "parameter_initial": [0.], "parameter_unitstyle": 4}}},
    obj("plugin", "plugin~", 30., 40., 2, 2, ["signal", "signal"]), obj("msg", "prepend output", 200., 110., 1, 1, [""]),
    obj("gen", "gen~", 30., 160., 2, 2, ["signal", "signal"], patcher=gen), obj("plugout", "plugout~", 30., 220., 2, 2, ["signal", "signal"])],
    [(("plugin", 0), ("gen", 0)), (("plugin", 1), ("gen", 1)), (("knob", 0), ("msg", 0)), (("msg", 0), ("gen", 0)), (("gen", 0), ("plugout", 0)), (("gen", 1), ("plugout", 1))],
    openinpresentation=1, devicewidth=240., dependency_cache=[], autosave=0)

def check(p, where="device"):  # every cable must join real sockets
    b = {x["box"]["id"]: x["box"] for x in p["boxes"]}; assert len(b) == len(p["boxes"]), where
    for l in p["lines"]:
        (s, o), (d, i) = l["patchline"]["source"], l["patchline"]["destination"]; assert o < b[s]["numoutlets"] and i < b[d]["numinlets"], (where, l)
    for x in b.values():
        if "patcher" in x: check(x["patcher"], x["id"])
check(device)
body = json.dumps({"patcher": device}, indent=1).encode() + b"\n\0"
data = b"ampf" + struct.pack("<I", 4) + b"aaaa" + b"meta" + struct.pack("<II", 4, 0) + b"ptch" + struct.pack("<I", len(body)) + body  # 'aaaa' = audio effect
open(sys.argv[1], "wb").write(data)
r = open(sys.argv[1], "rb").read(); n = struct.unpack("<I", r[28:32])[0]
assert r[:4] == b"ampf" and r[8:12] == b"aaaa" and len(r) == 32 + n and json.loads(r[32:32 + n].rstrip(b"\0"))["patcher"]["boxes"]
print("ok", len(r), "bytes")
