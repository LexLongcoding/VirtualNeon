# Captures the screenshots used by the user manual (docs/img/). Run from the project root.
import asyncio, json, os
from playwright.async_api import async_playwright
OUT='./docs/img/'
async def main():
    async with async_playwright() as p:
        exe = os.environ.get('CHROME')
        b = await p.chromium.launch(**({'executable_path': exe} if exe else {}), args=['--autoplay-policy=no-user-gesture-required'])
        pg = await b.new_page(viewport={'width':1640,'height':1000}, device_scale_factor=2)
        await pg.goto('file://' + os.path.abspath('VirtualNeon.html')); await pg.wait_for_timeout(500)
        await pg.click('#startBtn'); await pg.wait_for_timeout(700)
        await pg.evaluate("VN.loadPresetIndex(1)")  # Neon Lead
        await pg.evaluate("VN.setParam('p2_amt',0.25); VN.setParam('arp_s4',0); VN.setParam('arp_s12',0); VN.setParam('arp_s15',0)")
        await pg.evaluate("[60,64,67].forEach(n=>VN.noteOn(n,0.9))")
        await pg.wait_for_timeout(1200)
        await pg.mouse.move(5,5)
        await pg.evaluate("document.getElementById('hint').innerHTML='<b>Cutoff</b> <span class=\"k\">1.92 kHz</span> &mdash; Cutoff: the brightness of the sound. Turn it down to make it darker.'")
        await pg.evaluate("document.getElementById('midiIn').innerHTML='<option>All MIDI inputs</option>'")
        sb = await (await pg.query_selector('.synth')).bounding_box()
        await pg.screenshot(path=OUT+'full.png', clip={'x':sb['x']-6,'y':sb['y']-6,'width':sb['width']+12,'height':sb['height']+12})
        boxes = await pg.evaluate("""(() => { const o = {};
          document.querySelectorAll('.sec').forEach(s => { const t = s.querySelector('h3 span').textContent.trim(); const r = s.getBoundingClientRect(); o[t] = [r.x, r.y + scrollY, r.width, r.height]; });
          const add = (k, sel) => { const e = document.querySelector(sel); if (!e) return; const r = e.getBoundingClientRect(); o[k] = [r.x, r.y + scrollY, r.width, r.height]; };
          add('top', '.top'); add('kbrow', '.kbrow'); add('hint', '#hint'); add('panel', '#panel');
          return o; })()""")
        json.dump(boxes, open(OUT+'boxes.json','w'))
        for name,(x,y,w,h) in boxes.items():
            if name in ('panel',): continue
            fn = ''.join(c if c.isalnum() else '_' for c in name.lower())
            await pg.screenshot(path=OUT+f'sec_{fn}.png', clip={'x':x-4,'y':y-4,'width':w+8,'height':h+8})
        # context menu screenshot
        k = await pg.query_selector('.knob[data-p=flt_cutoff]'); bb = await k.bounding_box()
        await pg.mouse.click(bb['x']+bb['width']/2, bb['y']+bb['height']/2, button='right'); await pg.wait_for_timeout(200)
        m = await pg.query_selector('#menu'); mb = await m.bounding_box()
        await pg.screenshot(path=OUT+'menu.png', clip={'x':bb['x']-20,'y':bb['y']-20,'width':mb['x']+mb['width']-bb['x']+40,'height':mb['y']+mb['height']-bb['y']+40})
        print(list(boxes.keys()))
        await b.close()
asyncio.run(main())
