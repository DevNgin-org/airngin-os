# AirNgin OS 1.0.0 | ساخت مستقل و تست

این بسته سورس کامل لایه AirNgin نسخه ۰٫۵٫۰ و برنامه نمونه AirClimate نسخه ۱٫۰٫۰ است. سورس وابستگی خارجی ESP-IDF، هسته FreeRTOS آن و کامپایلر را جداگانه نصب کنید. هیچ افزونه یا Node.js لازم نیست. خروجی، یک برنامه یکپارچه است. OTA برنامه و SDK را با هم عوض می‌کند.

## ۱. آماده‌سازی مک Apple Silicon

اگر ESP-IDF 5.4.4 سالم دارید، فقط محیط آن را فعال کنید. در غیر این صورت در یک ترمینال جدید، با فرض نصب Homebrew و ابزارهای خط فرمان اپل، مسیر مستقل زیر را بسازید. پوشه مقصد نباید از قبل حاوی نصب دیگری باشد.

```bash
brew install cmake ninja dfu-util python@3.11
export PATH="$(brew --prefix python@3.11)/libexec/bin:$PATH"
mkdir -p "$HOME/esp"
git clone --branch v5.4.4 --recursive https://github.com/espressif/esp-idf.git "$HOME/esp/idf-airngin-5.4.4"
cd "$HOME/esp/idf-airngin-5.4.4"
./install.sh esp32s3,esp32,esp32s2,esp32c2,esp32c3,esp32c6
```

برای هر ترمینال جدید از دستورهای زیر استفاده کنید. اگر ZIP را جای دیگری استخراج کردید مسیر پروژه را تغییر دهید. به‌خاطر alias خراب نصب قدیمی، مسیر مستقیم idf.py استفاده می‌شود.

```bash
export PATH="$(brew --prefix python@3.11)/libexec/bin:$PATH"
. "$HOME/esp/idf-airngin-5.4.4/export.sh"
python "$IDF_PATH/tools/idf.py" --version
cd "$HOME/Downloads/AirNgin-OS-1.0.0"
```

راهنمای رسمی مک و لینوکس https://docs.espressif.com/projects/esp-idf/en/v5.4.4/esp32/get-started/linux-macos-setup.html

## ۲. تست بدون برد و کامپایل

دستورهای بعدی را از ریشه پروژه اجرا کنید. تست میزبان از cJSON همراه بسته استفاده می‌کند. در ویندوز برای کامپایل برنامه از محیط ESP-IDF PowerShell استفاده کنید. تست sh برای مک و لینوکس است.

```bash
sh tests/channels.sh
python tools/profile.py SERIAL_DEMO --target esp32s3
```

انتظار سه خط PASS برای تست و سپس تولید build/esp32s3/SERIAL_DEMO/AirClimate.bin به همراه بوت‌لودر و جدول پارتیشن را داشته باشید. برای برد دیگر esp32s3 را با نام هدف واقعی عوض کنید. دستور python tools/profile.py --help همه گزینه‌ها را نشان می‌دهد.

## ۳. فلش و تست عملی

از برد توسعه با فلش حداقل ۴ مگابایت و رابط UART0 استفاده کنید. فلش برنامه و جدول پارتیشن را عوض می‌کند. از داده‌ها نسخه پشتیبان داشته باشید. این نمونه GPIO واقعی را کنترل نمی‌کند.

```bash
python -m serial.tools.list_ports
PORT=/dev/cu.usbserial-0001
python tools/profile.py SERIAL_DEMO --target esp32s3 --port "$PORT"
```

نام پورت را از خروجی دستور اول بردارید. پس از بررسی برد، FLASH را تایپ کنید. مانیتور 115200 باز می‌شود. فرمان‌های زیر را تک‌تک بفرستید.

```text
temperature 30
temperature 26
temperature 21
status
```

فن مجازی ابتدا high می‌شود، در ۲۶ همان حالت را نگه می‌دارد و در ۲۱ به low می‌رسد. دما هر ۵ ثانیه گزارش می‌شود. fan fast و temperature 200 باید رد شوند. با Ctrl+] مانیتور را ببندید و سپس آزمون خودکار را اجرا کنید.

```bash
python tools/board.py "$PORT"
```

## ۴. تست شبکه

```bash
cp -n components/airngin/secrets.example.h components/airngin/secrets.h
```

فایل جدید را ویرایش کنید. برای COAP نام و رمز وای‌فای ۲٫۴ گیگاهرتز و AN_COAP_PEER برابر IPv4 کامپیوتر مجاز را وارد کنید. برای MQTT فیلدهای AN_PROJECT، AN_SERIAL، AN_CLIENT_ID، AN_USER و AN_PASSWORD را با داده ثبت‌شده پر کنید. برای AES، کلید AN_ENCRYPTION_KEY باید Base64 معادل ۳۲ بایت باشد. از انتشار secrets.h، پوشه build یا باینری حاوی اعتبارنامه خودداری کنید.

```bash
python tools/profile.py COAP --target esp32s3 --port "$PORT"
```

آدرس برد را از لاگ بردارید. برای کلاینت، در یک ترمینال دیگر و از ریشه پروژه، آدرس واقعی برد را جایگزین کنید.

```bash
python3 -m venv /tmp/airngin-coap
/tmp/airngin-coap/bin/python -m pip install aiocoap
/tmp/airngin-coap/bin/python tools/coap_client.py 192.168.1.80 30 --key temperature
/tmp/airngin-coap/bin/python tools/coap_client.py 192.168.1.80 get --key fan
```

انتظار high می‌رود. CoAP محلی بدون DTLS و پروفایل‌های TCP و TCP_AES روی پورت ۱۸۸۳ فقط برای آزمایش در شبکه کنترل‌شده مناسب‌اند. برای TLS یا TLS_AES از ۸۸۸۳ و دسترسی ساعت شبکه استفاده کنید. مثال ساخت بدون فلش در محیط ESP-IDF

```bash
python tools/profile.py TLS_AES --target esp32s3
```

فرمان MQTT روی PROJECT/ServerToDevice/SERIAL و گزارش روی PROJECT/DeviceToServer است. نمونه فرمان قبل از پوشش AES با جایگزینی سریال واقعی

```json
{"deviceSerial":"SERIAL","data":"{\"key\":\"fan\",\"value\":\"high\"}"}
```

## ۵. راه‌اندازی بی‌سیم و OTA

برای BLE یا SoftAP در پروفایل شبکه، AN_PRESET را صفر کنید، AN_SSID و AN_WIFI_PASSWORD را خالی بگذارید و AN_BLE یا AN_AP را 1 کنید. قالب خط را دقیقاً مانند نمونه نگه دارید. برای AN_POP و AN_AP_PASS دو مقدار تصادفی متفاوت ۱۲ تا ۴۸ نویسه‌ای بگذارید. ESP32-S2 فاقد BLE است. بعد از ساخت و فلش، در پنجره پنج‌ثانیه‌ای پس از پیام Setup حرف بزرگ B یا A را روی UART بفرستید. در کلاینت سازگار Espressif Security 1 دستگاه PROV_ را انتخاب کنید و با PoP تنظیمات وای‌فای را بدهید. AP صفحه وب ندارد. بعد از موفقیت برد ریست می‌شود. ذخیره در NVS رمزگذاری نشده است.

برای OTA آزمایشگاهی از ابتدا AN_OTA را 1 کنید. نسخه جدید را در device.cmake تغییر دهید، بیلد بگیرید و فقط باینری برنامه را روی HTTPS کنترل‌شده با Content-Length قرار بدهید. در مک هش را با shasum -a 256 روی فایل bin بگیرید. پس از اتصال برد به شبکه روی UART فرمان OTA سپس یک فاصله، هش ۶۴ رقمی و یک فاصله و URL کامل HTTPS را بفرستید. پاسخ AN_OTA_OK یا AN_OTA_FAIL است. دسترسی UART را محدود کنید. امضای تولید، جلوگیری از بازگشت به نسخه قدیمی و بازیابی خودکار خرابی بوت در این نسخه پیاده نشده‌اند.

## ۶. محل تغییر سورس

- components/airngin شامل کل کد اختصاصی SDK، ارتباط، رمزنگاری، OTA، راه‌اندازی و قوانین است.
- main/main.cpp نقطه ورود است. برای دریافت فرمان پیش از AIRNGIN_RELAY() تابع an_on_command را ثبت کنید. بعد از شروع، برای ارسال از an_send("temperature","24.6") استفاده کنید.
- main/device.h تعریف عملیات و قوانین است. اندیس‌ها از صفر آغاز می‌شوند. در این مثال ۰ دما و ۱ فن است. آرایه دوره‌ها باید به تعداد عملیات باشد. تعدادها را در فراخوانی انتهای فایل نیز اصلاح کنید.
- device.cmake مدل و نسخه برنامه را نگه می‌دارد. نام AirClimate.bin از نام مدل می‌آید.

## ۷. سرویس‌های نسخه ۱

پس از بوت در حالت سریال، دستور health را بفرستید. در نمونه پیش‌فرض انتظار پنج سرویس فعال، watchdog=1 و شمارنده رو به افزایش feeds را داشته باشید. مقدار boots در حافظه NVS باقی می‌ماند. نسخه آزمایشی از پنجره ۴۵ ثانیه‌ای Watchdog استفاده می‌کند. API سخت‌افزار، سرویس‌ها، رویدادها، ذخیره‌سازی و عیب‌یابی در docs/RUNTIME.md مستند شده‌اند. برای نمونه سرویس دما، در یک کپی پروژه فایل examples/telemetry.cpp را جایگزین main/main.cpp کنید. گزارش آزمون‌ها در TEST-RESULTS.md و مراحل انتشار در docs/RELEASE.md قرار دارد.
