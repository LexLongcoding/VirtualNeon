#!/usr/bin/env python3
"""Inlines params.js, presets.js, the worklet, the wasm engine (base64) and app.js
into one self-contained dist/VirtualNeon.html. The same file is embedded in the plugin."""
import base64, os, re

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
web = os.path.join(root, "web")
rd = lambda n: open(os.path.join(web, n), encoding="utf-8").read()
safe = lambda js: js.replace("</script", "<\\/script")

html = rd("index.html")
wasm_b64 = base64.b64encode(open(os.path.join(web, "vn_engine.wasm"), "rb").read()).decode()
subs = {
    r'<!--PARAMS--><script src="params.js"></script>': "<script>\n" + safe(rd("params.js")) + "</script>",
    r'<!--PRESETS--><script src="presets.js"></script>': "<script>\n" + safe(rd("presets.js")) + "</script>",
    r'<!--WORKLET--><script id="worklet-src" type="text/worklet" data-src="vn-worklet.js"></script>':
        '<script id="worklet-src" type="text/worklet">\n' + safe(rd("vn-worklet.js")) + "</script>",
    r"<!--WASM--><script>window.VN_WASM_URL = 'vn_engine.wasm';</script>": '<script>window.VN_WASM_B64="' + wasm_b64 + '";</script>',
    r'<!--APP--><script src="app.js"></script>': "<script>\n" + safe(rd("app.js")) + "</script>",
}
for k, v in subs.items():
    assert k in html, "marker missing: " + k
    html = html.replace(k, v)
os.makedirs(os.path.join(root, "dist"), exist_ok=True)
out = os.path.join(root, "dist", "VirtualNeon.html")
open(out, "w", encoding="utf-8").write(html)
# copy for the plugin build (embedded as binary data)
open(os.path.join(root, "plugin", "Resources", "VirtualNeon.html") if os.path.isdir(os.path.join(root, "plugin", "Resources")) else out, "w", encoding="utf-8").write(html)
# top-level copy: the file people should double-click
open(os.path.join(root, "VirtualNeon.html"), "w", encoding="utf-8").write(html)
print(f"bundle: {out} ({len(html)//1024} KB)")
