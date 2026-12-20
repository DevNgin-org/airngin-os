"""Use an independent build directory and sdkconfig for each profile."""
import argparse, os, sys, subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root)
p=argparse.ArgumentParser()
p.add_argument('mode',type=str.upper,choices=sorted(x.stem for x in Path('profiles').glob('*.defaults')))
p.add_argument('--port',help='Flash the selected build and monitor UART')
p.add_argument('--target',choices=['esp32','esp32s3','esp32c3','esp32s2','esp32c2','esp32c6'],default='esp32s3')
a=p.parse_args()
os.environ['IDF_TARGET']=a.target
if 'IDF_PATH' not in os.environ: p.error('Open an ESP-IDF 5.4.4 terminal')
if a.mode!='SERIAL_DEMO' and not Path('components/airngin/secrets.h').exists():
    p.error('Configure components/airngin/secrets.h using secrets.example.h first')
b=Path('build')/a.target/a.mode
b.mkdir(exist_ok=True,parents=True)
cfg=b/'profile.sdkconfig'
cfg.write_text(Path('sdkconfig.defaults').read_text()+'\n'+Path('profiles',a.mode+'.defaults').read_text())
if a.mode!="SERIAL_DEMO" and "#define AN_BLE 1" in Path("components/airngin/secrets.h").read_text().splitlines():
    if a.target=='esp32s2': p.error('ESP32-S2 has no Bluetooth. Set AN_BLE to 0.')
    with cfg.open("a") as f: f.write("\nCONFIG_BT_ENABLED=y\nCONFIG_BT_NIMBLE_ENABLED=y\nCONFIG_BTDM_CTRL_MODE_BLE_ONLY=y\n")
cmd=[sys.executable,str(Path(os.environ['IDF_PATH'])/'tools/idf.py'),'-B',str(b),
     '-D','SDKCONFIG='+cfg.resolve().as_posix(),'-D','IDF_TARGET='+a.target]
subprocess.run(cmd+['reconfigure','build'],check=True)
if "#define CONFIG_AN_"+a.mode+" 1" not in (b/"config/sdkconfig.h").read_text().splitlines():
    raise SystemExit("Profile mismatch")
if a.port:
    if input('Replaces firmware on the connected board. Type FLASH: ')!='FLASH':sys.exit(1)
    subprocess.run(cmd+['-p',a.port,'flash','monitor'],check=True)
