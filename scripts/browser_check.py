from pathlib import Path
from playwright.sync_api import sync_playwright
import json
root=Path(__file__).resolve().parents[2]
preview=root/'HydroShield_Demo.html'
if not preview.exists(): preview=Path(__file__).resolve().parents[1]/'preview'/'HydroShield_Demo.html'
with sync_playwright() as p:
 b=p.chromium.launch(executable_path='/usr/bin/chromium',headless=True,args=['--no-sandbox']); page=b.new_page(viewport={'width':1440,'height':950},accept_downloads=True); errors=[];page.on('pageerror',lambda e: errors.append(str(e)));page.set_content(preview.read_text());page.get_by_text('Water quality is good',exact=True).wait_for();page.screenshot(path=str(root/'HydroShield_Dashboard.png'),full_page=True)
 page.get_by_role('button',name='Caution',exact=True).click();page.get_by_text('Water quality needs attention',exact=True).wait_for()
 page.get_by_role('button',name='Poor',exact=True).click();page.get_by_role('dialog').wait_for();page.screenshot(path=str(root/'HydroShield_Warning.png'));page.get_by_role('button',name='Acknowledge Warning').click();page.get_by_role('button',name='Poor',exact=True).click();assert page.get_by_role('dialog').count()==0
 page.get_by_role('button',name='Alerts',exact=True).click();assert page.get_by_text('Active · Acknowledged').count()==1
 page.get_by_role('button',name='Dashboard',exact=True).click();page.get_by_role('button',name='Good',exact=True).click();page.get_by_role('button',name='Alerts',exact=True).click();assert page.get_by_text('Resolved · Acknowledged').count()==1
 page.get_by_role('button',name='Dashboard',exact=True).click();page.get_by_role('button',name='Offline',exact=True).click();page.get_by_text('Water quality is unknown',exact=True).wait_for();page.get_by_role('button',name='Sensor fault',exact=True).click();page.get_by_text('Water quality is unknown',exact=True).wait_for();page.get_by_role('button',name='Device Monitoring',exact=True).click();assert page.get_by_text('Fault / invalid').count()==2
 page.get_by_role('button',name='Analytics',exact=True).click();assert page.get_by_text('Water quality distribution').count()==1
 page.get_by_role('button',name='Historical Data',exact=True).click();page.get_by_role('button',name='Next',exact=True).click();assert page.get_by_text('Page 2 of 5').count()==1
 with page.expect_download() as d: page.get_by_role('button',name='Export CSV').click()
 assert d.value.suggested_filename=='hydroshield-readings.csv'
 page.get_by_role('button',name='Settings',exact=True).click();page.get_by_role('button',name='Dark',exact=True).click();assert page.locator('.shell.dark').count()==1
 page.get_by_role('spinbutton',name='TDS caution begins (ppm)').fill('900');page.get_by_role('button',name='Save thresholds').click();page.get_by_text('Invalid thresholds.',exact=False).wait_for()
 page.get_by_role('button',name='Live',exact=True).click();page.get_by_text('Live mode requires Supabase configuration.',exact=False).wait_for()
 page.get_by_role('button',name='Dashboard',exact=True).click();page.get_by_role('button',name='Good',exact=True).click();page.screenshot(path=str(root/'HydroShield_Dark.png'),full_page=True)
 mobile=b.new_page(viewport={'width':390,'height':844},is_mobile=True,has_touch=True);mobile.on('pageerror',lambda e:errors.append(str(e)));mobile.set_content(preview.read_text());mobile.get_by_text('Water quality is good',exact=True).wait_for();assert mobile.evaluate('document.documentElement.scrollWidth <= innerWidth');mobile.screenshot(path=str(root/'HydroShield_Mobile.png'),full_page=True);mobile.get_by_role('button',name='Toggle navigation').click();mobile.get_by_role('button',name='Analytics',exact=True).click();assert mobile.get_by_role('heading',name='Analytics').count()==1
 assert not errors,errors
 print('PASS: dashboard, five scenarios, incident deduplication/acknowledgment/resolution, all six pages, CSV, pagination, themes, settings validation, unconfigured live state, mobile layout, no page errors.')
 b.close()
