# From checkout to a running board

## Host setup

Use the [official instructions](https://docs.espressif.com/projects/esp-idf/en/v5.4.4/esp32/get-started/linux-macos-setup.html) for host prerequisites. The desktop C tests need a compiler with C11 support and a POSIX shell. For Apple Silicon use an arm64 terminal, Xcode command line tools and Homebrew. Keep an existing working 5.4.4 installation. For a fresh install use a new directory without spaces.

```sh
# macOS only
brew install cmake ninja dfu-util python@3.11
export PATH="$(brew --prefix python@3.11)/libexec/bin:$PATH"
```

On Ubuntu or Debian use the prerequisites listed by Espressif, including git, build-essential, python3-venv, cmake, ninja-build and libusb. Install the SDK once on macOS or Linux.

```sh
mkdir -p "$HOME/esp"
git clone --branch v5.4.4 --recursive https://github.com/espressif/esp-idf.git "$HOME/esp/airngin-idf"
cd "$HOME/esp/airngin-idf"
./install.sh esp32,esp32s2,esp32s3,esp32c2,esp32c3,esp32c6
```

In each new shell, first change to the extracted project root, then activate the installed SDK. On Windows use the ESP-IDF PowerShell prompt for 5.4.4 and a port such as COM5. Use WSL or Linux for the host suite.

```sh
. "$HOME/esp/airngin-idf/export.sh"
python "$IDF_PATH/tools/idf.py" --version
python -m serial.tools.list_ports
python tools/profile.py --help
```

The wrapper uses the active Python executable and IDF_PATH directly. A stale idf.py alias pointing to a missing interpreter will not fix an incomplete SDK. Open a clean terminal and source a valid export.sh.

## Build and flash

Use the actual chip name, with no hyphen. The six build targets are esp32, esp32s2, esp32s3, esp32c2, esp32c3 and esp32c6. Confirm your module has at least 4 MB of flash and a UART0 console. ESP32-S2 has no BLE. Package pins, USB routing, flash and PSRAM reservations differ by board.

```sh
python tools/profile.py SERIAL_DEMO --target esp32s3
python tools/profile.py SERIAL_DEMO --target esp32s3 --port /dev/ttyUSB0
```

Each build regenerates build/<target>/<mode>/profile.sdkconfig from sdkconfig.defaults and profiles/<mode>.defaults. Edit the source defaults for lasting changes. Output includes AirClimate.bin, bootloader/bootloader.bin, partition_table/partition-table.bin and flash_args. Use the wrapper for first flash. The application binary alone is insufficient on a blank board. Check the image fits the smallest OTA partition. Close other serial tools before opening the monitor. A board that fails to enter download mode may require holding BOOT while tapping RESET.

If the SDK, board or model changes, move the affected build subdirectory aside and rebuild. Keep build artifacts private. For a disposable container build on a clean checkout with Docker installed, run the following in a POSIX shell. The container writes files into the mounted directory.

```sh
docker run --rm -v "$PWD:/project" -w /project espressif/idf:v5.4.4 bash -ec 'python tools/profile.py SERIAL_DEMO --target esp32s3'
```

Continue with [tests](TESTING.md) and [network setup](NETWORK.md).
