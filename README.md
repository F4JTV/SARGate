# SARGate

**Cospas-Sarsat 406 MHz beacon decoder and APRS gateway.**

SARGate is a C++17 / Qt 6 / QML application for Windows, Linux (including
Raspberry Pi OS) and Android. It decodes first-generation Cospas-Sarsat
406 MHz distress beacons (EPIRB, ELT, PLB) from the audio of a receiver - a
sound card input or a virtual audio cable from an SDR program - and relays the
position of each decoded beacon as an APRS object:

* on RF, through the **integrated modem** (Dire Wolf 1.8.1 compiled into
  SARGate: no other program to install, on Android too) or an external TNC
  program such as Direwolf (KISS TCP or AGWPE TCP),
* on APRS-IS,
* or both.

![Decoder page](docs/screenshots/decoder.png)

<img src="docs/screenshots/gateway.png" width="640" alt="APRS gateway page"> <img src="docs/screenshots/phone.png" width="200" alt="Phone layout">

The interface is available in English and French (Audio & settings -> Language).

> **Real distress beacons.** Decoding a beacon does not replace the
> Cospas-Sarsat alert chain. Report any real distress beacon to the rescue
> coordination centre.

---

## Decoding

### Signals

| Chain | What reaches the sound card | Typical source |
|---|---|---|
| **FM Biphase-L, NFM audio** | The Biphase-L wave itself (data carried on frequency) | Exercise generators in FM mode (dec406-style signal), NFM receiver |
| **PM ±1.1 rad, NFM audio** | The derivative of the phase, from the FM discriminator; SARGate integrates it | Real beacons (C/S T.001) and PM exercise signals, NFM receiver |
| **PM ±1.1 rad, USB audio** | The carrier as a tone in the audio, phase-modulated | Receiver in USB/SSB mode |

All three chains run in parallel on the same audio (the default), so you do
not have to tell SARGate how the receiver is set up. Each chain:

1. recovers the 800 Hz half-bit clock with a DPLL (bit rate 400 bit/s ±2 %),
2. slices the bits under both half-bit pairings and both audio polarities,
3. looks for the 24-bit header (15 × `1` + frame sync, normal `000101111` or
   self-test `011010000`),
4. checks the BCH-1 (82,61) and BCH-2 (38,26) codes and corrects up to 2 bits
   in BCH-1, 1 bit in BCH-2 and 2 bits in total.

The USB chain tracks the residual carrier (cos 1.1 = 45 % of the power) with a
frequency-locked loop for acquisition during the 160 ms unmodulated carrier,
then a type-2 PLL; the phase error is the modulation.

When several chains decode the same burst, the result that needed the fewest
corrections wins. A chain fed with the wrong kind of audio produces many bit
errors, which BCH can occasionally "correct" into a different, valid-looking
message; this arbitration and the correction limits remove that case.

Any input sample rate from 8 kHz works (44.1, 48, 96 kHz...); the audio is
decimated to 8-12 kHz internally. A Raspberry Pi has plenty of headroom: the
decoder runs about 150 times faster than real time on one desktop core.

### Measured performance

From `tests/test_decoder.cpp`: 20 bursts per point, beacon bit rate +0.4 %,
frequency offset, CNR in the receiver bandwidth (12 kHz NFM, 2.4 kHz USB).

| Chain | 20 dB | 12 dB | 10 dB | 8 dB | 6 dB | 4 dB |
|---|---|---|---|---|---|---|
| FM Biphase-L, NFM | 20 | 20 | 20 | 20 | 20 | 18 |
| PM ±1.1 rad, NFM | 20 | 20 | 20 | 20 | 9 | 0 |
| PM ±1.1 rad, USB | 20 | 20 | 20 | 18 | 10 | 9 |

No frame was decoded from 20 minutes of NFM and USB receiver noise, and no
wrong frame came out of 2,400 bursts at CNR 2 to 8 dB.

### Receiver set-up

* **NFM:** use the flat discriminator output if the receiver has one (9k6
  data port, SDR program audio with de-emphasis off). The 300 Hz high-pass of a
  speaker output distorts the Biphase-L wave; de-emphasis alone is tolerated.
* **USB:** tune so that the carrier gives a tone between about 1.4 and
  2.2 kHz, so the whole PM spectrum fits in the SSB filter.
* **Level:** aim for -30 to -10 dBFS on a burst (meter on the Beacons page).
  Avoid clipping.

### Protocols

All first-generation protocols are interpreted, with the full field table in
the Beacon details panel:

* **Standard location**: EPIRB-MMSI, EPIRB serial, PLB serial, ELT serial,
  ELT 24-bit aircraft address, ELT aircraft operator designator, ship security
  (SSAS), standard test. Position to 4 seconds of arc (coarse 1/4° + offset).
* **National location**: ELT, EPIRB, PLB, national test.
* **RLS location** and **ELT(DT) location** (including the cancellation message).
* **User protocols** (short message, no position) and **user-location**
  (long message, position to 4 minutes): maritime MMSI / call sign, radio call
  sign, aviation registration, serial user (ELT, float-free and non float-free
  EPIRB, PLB, 24-bit address, operator designator), test, orbitography,
  national.

Shown for every beacon: 15 Hex ID, 22/30-hex message, country (MID), MMSI
when there is one, position and its resolution, position source, 121.5 MHz
homing, BCH corrections, decoding chain and eye opening.

Position display (Audio & settings -> Appearance), WGS84:

| Format | Example |
|---|---|
| Degrees, minutes, seconds (default) | `43°45'12.0"N  7°25'32.0"E` |
| Degrees and decimal minutes | `43°45.200'N  7°25.533'E` |
| Decimal degrees | `43.75333°N  7.42556°E` |
| UTM | `32T 373248mE 4845681mN` |
| MGRS | `32T LP 73247 45681` |

The decimal separator follows the interface language. UTM includes the Norway
and Svalbard zone exceptions; above 84°N and below 80°S (UPS area) UTM and
MGRS fall back to DMS. The conversions are checked against PROJ (UTM, within
0.1 mm) and GeoTrans (MGRS) on 423 points (`tests/test_geo.cpp`). The format
does not change the APRS objects, which always use the APRS position format.

Second-generation beacons (C/S T.018, spread spectrum) are not decoded.
Beacons without an encoded position cannot be located from audio (no Doppler
processing).

---

## APRS gateway

### Object format

Each beacon is sent as an APRS object from your station callsign, destination
`APZ406`, timestamped in UTC:

```
N0CALL-10>APZ406,WIDE1-1,WIDE2-1:;227006789*181752z4341.73N/00716.33Es406 EPIRB 1C640350A6FFBFF FR 121.5
```

* **Name:** the MMSI (9 digits) when the beacon carries one (EPIRB-MMSI,
  maritime user protocol), otherwise the 9 characters of the 15 Hex ID that
  carry the beacon identity (the last digits of a location-protocol Hex ID are
  the default position bits, identical for every beacon).
* **Comment** (43 characters at most): `[EXERCISE]` in exercise mode, `[TEST]`
  for test protocols, `406`, beacon type, full 15 Hex ID, country code and
  `121.5` when there is a homing transmitter (the last two are dropped when they
  do not fit).
* **Symbol:** by beacon type (ship for EPIRB, small aircraft for ELT, person
  for PLB, emergency otherwise), or the emergency symbol for every beacon.

### When a beacon is sent

* At its first frame, again as soon as its position changes, then as a
  reminder (every 5 minutes by default) while it keeps transmitting.
* **Self-test frames are never relayed.**
* **Ship security alerts (SSAS) are never relayed**: they are covert by design.
* Beacons without an encoded position, and ELT(DT) cancellation messages, are
  listed but not relayed.
* A frame that needed BCH corrections is held until an identical frame (same
  30-hex message) confirms it. Beacons repeat their message about every 50 s.
* **Exercise mode** (APRS gateway page) adds `[EXERCISE]` at the start of every
  comment. Use it whenever exercise signals are on the air, so nobody takes them
  for a real distress; the top bar shows it while it is on.

### TNC (RF)

The **Link** of the TNC card on the APRS gateway page chooses how the objects
reach the air:

| Link | What sends the packets |
|---|---|
| Integrated modem (Dire Wolf) | Dire Wolf 1.8.1 built into SARGate, on a sound card of its own choice |
| KISS TCP | an external TNC program, e.g. Direwolf on `127.0.0.1:8001` |
| AGWPE TCP | an external TNC program, e.g. Direwolf on `127.0.0.1:8000` |

**Test transmission** sends an APRS status packet (`>SARGate <version> 406
MHz gateway test`) through the chosen link, to check the audio level and the
PTT. The digipeater path (`WIDE1-1,WIDE2-1` by default) can be emptied for
direct transmission.

#### Integrated modem

<img src="docs/screenshots/modem.png" width="640" alt="Integrated modem settings">

The integrated modem is Dire Wolf 1.8.1 (https://github.com/wb2osz/direwolf)
compiled into the application, through the embedded core of AX25Chess. Its
`direwolf.conf` is written from the settings of the *Integrated modem* card
each time it starts:

| Setting | Notes |
|---|---|
| Transmit audio | sound card of the VHF transmitter (ALSA card on Linux, device name on Windows, the system route on Android) |
| Listen to the radio | receive audio for Dire Wolf's carrier detect: it waits for a clear channel before transmitting. **Off = transmit only**: the modem input is silence and the sound card input stays free for the 406 MHz receiver (default on Android, where the phone has one input) |
| Receive audio | sound card the modem listens on, when listening |
| Speed | 1200 baud (VHF APRS) or 300 baud (HF APRS) |
| PTT | VOX, serial port RTS or DTR, or CM108 GPIO (USB sound card interfaces such as the Digirig) |
| TX delay, TX tail | flags before and after the data, in ms |

Choose **My own direwolf.conf** to load a file of your own instead (any
`ADEVICE`, `PTT RIG` excepted unless built with Hamlib, several channels...)
and the channel the objects go out on. **Show direwolf.conf** displays the file
the modem loads.

The modem keeps running while it is the link in use. A failed start (a USB
sound card unplugged, say) or a fault is retried after 5 s, then 10, 20, up to
a minute, so an unattended gateway recovers on its own; objects decoded
meanwhile wait for it. The activity log shows Dire Wolf's own messages and
every frame it transmits.

On Linux, the serial PTT needs the user in the `dialout` group, and the CM108
PTT write access to `/dev/hidraw*`: the .deb installs a udev rule
(`99-sargate-cm108.rules`) that gives it to the `audio` group.

On Android, the PTT goes through the USB host API: the first CM108 sound card
or USB serial adapter (CDC-ACM, FTDI, CP210x, CH34x, PL2303) found; Android
asks for permission the first time. A foreground service keeps the receiver,
the modem and APRS-IS running with the screen off.

#### External TNC

Defaults match Direwolf: KISS on port 8001, AGWPE on port 8000, both on
`127.0.0.1`. A minimal Direwolf configuration for a separate VHF transceiver:

```
ADEVICE plughw:1,0
CHANNEL 0
MYCALL N0CALL-10
MODEM 1200
PTT /dev/ttyUSB0 RTS
KISSPORT 8001
AGWPORT 8000
```

SARGate reconnects on its own and queues the last packets while the TNC is
unreachable.

### APRS-IS

Enable APRS-IS, keep `rotate.aprs2.net:14580` or set your own server. The
passcode is computed from the callsign unless you enter one. The login status
(verified / unverified) is shown on the page; an unverified login cannot send.

---

## Audio input

| Platform | How to feed SARGate |
|---|---|
| **Windows** | A sound card input, or a virtual audio cable (VB-CABLE...) from the SDR program. Set the cable to 48 kHz if possible. |
| **Linux / Raspberry Pi OS** | Any PulseAudio or PipeWire source. See the note below for virtual cables. |
| **Android** | A USB sound card through an OTG adapter, or the microphone input. Grant the microphone permission; keep SARGate in the foreground (it keeps the screen on while decoding, which can be turned off). |

Stereo inputs: choose left, right or the mix in Audio & settings.

**Virtual cable on Linux.** Qt does not list monitor sources, so the monitor
of a null sink cannot be selected directly. Add a remapped source on it:

```sh
# a sink for the SDR program to play into
pactl load-module module-null-sink sink_name=sdr sink_properties=device.description=SDR_cable
# a regular source that SARGate can open
pactl load-module module-remap-source master=sdr.monitor source_name=sdr_in \
    source_properties=device.description=SDR_cable_input
```

Then send the SDR program's audio to `SDR_cable` and select `SDR_cable_input`
in SARGate. The same commands work with PipeWire (`pipewire-pulse`).

---

## Building

Qt 6.4 or newer with **Qt Multimedia** and **Qt Linguist tools** (for the
translation). Ubuntu 24.04 and Raspberry Pi OS Bookworm ship Qt 6.4.2.

The integrated modem is built from the Dire Wolf **1.8.1** sources, which
`scripts/fetch_direwolf.sh` clones into `external/direwolf` and patches with
`patches/direwolf` (git, patch and network access are needed once; every build
script runs it). The patches let the core be stopped and started again inside
the application, and add a `null` audio input: silence at the real sample rate,
for the transmit-only mode. On Linux the core needs the ALSA and udev
development files (`libasound2-dev libudev-dev`).

### Linux (Ubuntu 24.04, Debian 12/13)

```sh
packaging/linux/build_linux.sh --deps    # installs the build dependencies, then builds
packaging/linux/make_deb.sh              # dist/sargate_<version>_<distro>_<arch>.deb
sudo apt install ./dist/sargate_1.0.0_ubuntu24.04_amd64.deb
```

The package is named after the distribution it was built on (`ID` and
`VERSION_ID` from `/etc/os-release`), e.g. `ubuntu24.04`, `debian12`, and
`raspios12` on Raspberry Pi OS. Build on the distribution you target.

### Raspberry Pi OS

On the Pi itself (Bookworm, 64-bit or 32-bit):

```sh
packaging/linux/build_linux.sh --deps
packaging/linux/make_deb.sh              # dist/sargate_1.0.0_raspios12_arm64.deb (or armhf)
```

### AppImage

```sh
packaging/linux/make_appimage.sh                 # in a container (Docker or Podman)
packaging/linux/make_appimage.sh --arch aarch64  # Raspberry Pi / ARM64, Debian 12 base
packaging/linux/make_appimage.sh --native        # with this machine's Qt (quicker, less portable)
```

The container build gives an AppImage that runs on glibc 2.28+ (x86_64,
AlmaLinux 8 + official Qt 6.8 with Qt Multimedia) or 2.36+ (aarch64, Debian
12). linuxdeploy and its Qt plugin are downloaded on the first run.

The container image is built once and reused. After a change to a Dockerfile
in `packaging/linux/appimage/`, rebuild it:

```sh
packaging/linux/make_appimage.sh --rebuild-image
```

The x86_64 image checks that every library needed by Qt Multimedia and its
FFmpeg plugin is installed, and lists the missing ones if not. The images also
carry the ALSA and udev development files of the integrated modem: an image
built before it must be rebuilt once with `--rebuild-image`.

### Windows (installer + portable)

From the "x64 Native Tools Command Prompt for VS 2022", with Qt for MSVC 2022
64-bit including Qt Multimedia, Inno Setup 6, git, and the Visual Studio
component **C++ Clang Compiler for Windows**: the Dire Wolf sources use GCC
extensions that `cl.exe` refuses, so the script compiles the whole project with
`clang-cl` (MSVC ABI, compatible with the Qt MSVC binaries), as AX25Chess does:

```bat
set QTDIR=C:\Qt\6.8.3\msvc2022_64
packaging\windows\build_windows.bat
```

Output in `dist\`: `SARGate-<version>-setup.exe` and
`SARGate-<version>-windows-x64-portable.zip`. The portable build contains a
`portable` marker file: its settings are kept in a `settings` folder next to
`sargate.exe` instead of the registry.

### Android

```sh
export QT_ANDROID=~/Qt/6.8.3/android_arm64_v8a   # with Qt Multimedia
export ANDROID_SDK_ROOT=~/Android/Sdk
packaging/android/build_android.sh               # dist/SARGate-<version>-android-arm64-v8a.apk
```

The integrated modem uses Oboe for its audio (fetched from GitHub by CMake)
and the USB host API for its PTT. The script derives `android/AndroidManifest.xml`
from Qt's template and adds the foreground service and the USB host feature.

### Tests

```sh
SARGATE_TESTS=1 packaging/linux/build_linux.sh   # builds and runs the tests
build-linux/sargate_test_decoder 0 stress        # low-CNR endurance run
build-linux/sargate_test_decoder 0 wav demo.wav  # 48 kHz demo recording (7 bursts)
build-linux/sargate_decode_wav recording.wav     # decodes a WAV file, prints every frame
```

The decoder tests build their reference frames and bursts with an independent
406 MHz generator (`tests/reference`, from the SARGen exercise signal
generator), then pass them through NFM (discriminator, with and without
de-emphasis) and USB receiver models with noise, frequency offset, ±1 %
bit-rate offset and inverted audio. They also check the BCH correction, the
interpretation of every protocol family and the absence of false decodes on
noise. `tests/test_aprs.cpp` checks the object format, passcode, AX.25, KISS
and AGWPE encodings, and `tests/test_geo.cpp` the position formats (reference
table regenerated with `tests/tools/gen_geo_reference.py`).

`tests/test_modem.cpp` checks the generated `direwolf.conf`, then, on Linux,
starts the embedded core on ALSA's `null` device, sends a frame (PTT keyed and
released), checks the idle load of the `null` input, restarts the core three
times and stops it. Given an ALSA output device (a `file` PCM), it writes the
transmitted audio there, which Dire Wolf's `atest` decodes.

`demo.wav` can be played into a virtual cable to try the whole chain
(decoder, integrated modem or Direwolf, APRS-IS) without a receiver.

### Translation

```sh
cmake --build build --target sargate_lupdate   # refresh i18n/sargate_fr.ts
python3 i18n/tools/fill_fr.py                  # apply the French strings
```

The `.qm` file is compiled and embedded at build time.

---

## Project layout

```
src/core/      decoder and APRS encoding, plain C++17 (no Qt)
  Demod406     audio chains, DPLL, sync search, chain arbitration
  Bch406       BCH-1 / BCH-2 check and correction
  Message406   protocol interpretation, 15 Hex ID, positions
  MidTable     Maritime Identification Digits (country codes)
  Geo          position formats: DMS, DM, DD, UTM, MGRS
  Aprs         object, comment, passcode, AX.25 / KISS / AGWPE
src/app/       Qt services exposed to QML
  AudioEngine  audio capture in a worker thread (Qt Multimedia)
  DecoderService, BeaconListModel, AprsGateway, TcpLinks, UiSettings
src/modem/     integrated modem
  IntegratedModem, ModemConfig   settings, direwolf.conf, restarts (QML "Modem")
  DirewolfEngine, dw_embed, ...  embedded Dire Wolf core (from AX25Chess)
  audio_oboe, ptt_android, AndroidPtt   Android audio and USB PTT
external/direwolf/  Dire Wolf 1.8.1 sources (scripts/fetch_direwolf.sh)
patches/direwolf/   patches applied to them
android/src/   Java side: USB PTT, foreground service
qml/SARGateUi/ user interface (Qt Quick Controls, Fusion style)
i18n/          French translation
packaging/     Linux (.deb, AppImage), Windows (Inno Setup), Android
tests/         decoder and APRS tests, reference generator
```

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).

The integrated modem is Dire Wolf by John Langner, WB2OSZ, GPL-2.0-or-later,
and its embedding layer comes from AX25Chess (GPL-2.0-or-later).
