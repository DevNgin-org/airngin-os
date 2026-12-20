"""Generate offline build-only settings. Never overwrite local credentials."""
from pathlib import Path
import sys
a = Path('components/airngin')
values = dict(SSID='"DEMO"', WIFI_PASSWORD='"test-only"', PROJECT='"TEST"', SERIAL='"DEMO01"',
              CLIENT_ID='"TEST_DEMO01"', USER='"demo"', PASSWORD='"example"',
              ENCRYPTION_KEY='"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA="',
              COAP_PEER='"192.0.2.1"', AP='1', BLE='0' if 'esp32s2' in sys.argv else '1',
              OTA='1', POP='"dummy-only-pop"', AP_PASS='"dummy-only-ap"')
with (a/'secrets.h').open('x') as out:
    for line in (a/'secrets.example.h').read_text().splitlines():
        if line.startswith('#define AN_'):
            _, key, default = line.split(maxsplit=2)
            line = f'#define {key} {values.get(key[3:], default)}'
        print(line,file=out)
