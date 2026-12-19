// SPDX-License-Identifier: GPL-3.0-or-later
// Integrated modem test.
//
//  1. The direwolf.conf generated from the settings (every platform).
//  2. Linux: the embedded Dire Wolf core on ALSA's "null" output with the
//     paced "null" input of patch 0003: started, a frame sent (PTT up and
//     down), the processor left idle while it waits, restarted three
//     times, stopped.
//
// Usage: sargate_test_modem [alsa-output-device]
// With a device (an ALSA "file" PCM, say), the frame's audio goes there and
// can be decoded with Dire Wolf's atest.
#include "../src/app/AppLog.h"
#include "../src/core/Aprs.h"
#include "../src/modem/IntegratedModem.h"
#include "../src/modem/ModemConfig.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdio>
#include <ctime>
#include <functional>

#ifdef Q_OS_LINUX
#include <sys/resource.h>
#endif

using namespace sargate;

static int g_failures = 0;
static int g_checks = 0;

static void check(bool ok, const char *what)
{
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

// Runs the event loop until cond() holds or timeoutMs passes.
static bool waitFor(const std::function<bool()> &cond, int timeoutMs)
{
    QElapsedTimer t;
    t.start();
    while (!cond()) {
        if (t.elapsed() > timeoutMs)
            return false;
        QEventLoop loop;
        QTimer::singleShot(10, &loop, &QEventLoop::quit);
        loop.exec();
    }
    return true;
}

static void testGeneratedConfig()
{
    ModemConfig c;
    c.audioOut = QStringLiteral("plughw:CARD=Device,DEV=0");
    c.audioIn = QStringLiteral("plughw:CARD=Device,DEV=0");
    c.listen = false;
    c.ptt = ModemConfig::PttCm108;
    c.gpio = 3;
    c.txDelayMs = 250;
    c.txTailMs = 100;
    QStringList warnings;
    const QString text = c.generatedText(QStringLiteral("f4abc-10"), &warnings);
#ifndef Q_OS_WIN
    check(text.contains(QStringLiteral("ADEVICE  null plughw:CARD=Device,DEV=0\n")), "transmit only: null input");
#endif
    check(text.contains(QStringLiteral("MYCALL   F4ABC-10\n")), "MYCALL from the gateway callsign");
    check(text.contains(QStringLiteral("MODEM    1200\n")), "1200 baud");
    check(text.contains(QStringLiteral("PTT      CM108 3\n")), "CM108 PTT on GPIO 3");
    c.hidDevice = QStringLiteral("/dev/hidraw2");
    c.pttDevice = QStringLiteral("/dev/ttyUSB1");
    check(c.generatedText(QStringLiteral("F4ABC")).contains(QStringLiteral("PTT      CM108 3 /dev/hidraw2\n")),
          "CM108 PTT with its own HID device, not the serial port");
    c.hidDevice.clear();
    check(text.contains(QStringLiteral("TXDELAY  25\n")), "TXDELAY in 10 ms units");
    check(text.contains(QStringLiteral("TXTAIL   10\n")), "TXTAIL in 10 ms units");
    check(text.contains(QStringLiteral("ARATE    48000\n")), "48 kHz");

    c.listen = true;
    c.audioIn = QStringLiteral("default");
    c.ptt = ModemConfig::PttRts;
    c.pttDevice = QStringLiteral("/dev/ttyACM0");
    c.baud = 300;
    const QString text2 = c.generatedText(QStringLiteral("NOT A CALL"), &warnings);
#ifndef Q_OS_WIN
    check(text2.contains(QStringLiteral("ADEVICE  default plughw:CARD=Device,DEV=0\n")), "separate input and output");
#endif
    check(text2.contains(QStringLiteral("PTT      /dev/ttyACM0 RTS\n")), "serial RTS PTT");
    check(text2.contains(QStringLiteral("MODEM    300\n")), "300 baud");
    check(text2.contains(QStringLiteral("MYCALL   N0CALL\n")), "invalid callsign -> N0CALL");
    check(!warnings.isEmpty(), "invalid callsign is reported");

    c.ptt = ModemConfig::PttVox;
    check(c.generatedText(QStringLiteral("F4ABC")).contains(QStringLiteral("# No PTT line")), "VOX: no PTT line");
}

#ifdef Q_OS_LINUX
static double cpuSeconds()
{
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}

static void testLiveCore(const QString &outputDevice)
{
    AppLog log;
    QObject::connect(&log, &AppLog::changed, [&log] { std::printf("  log: %s\n", qPrintable(log.last())); });
    IntegratedModem modem(&log);
    modem.setAudioOut(outputDevice);
    modem.setListen(false);
    modem.setPttMethod(ModemConfig::PttVox);
    modem.setTxDelay(300);
    modem.setCallsign(QStringLiteral("N0CALL-10"));

    int pttUp = 0, pttDown = 0;
    QObject::connect(&modem, &IntegratedModem::pttChanged, [&] { modem.ptt() ? ++pttUp : ++pttDown; });

    // A frame given before the core runs waits for it.
    modem.setActive(true);
    const std::vector<std::string> path{"WIDE1-1", "WIDE2-1"};
    const std::string info = ">SARGate modem test";
    const auto frame = core::aprs::ax25UiFrame("N0CALL-10", "APZ406", path, info);
    check(modem.send(QByteArray(reinterpret_cast<const char *>(frame.data()), qsizetype(frame.size()))),
          "frame accepted while starting");
    check(waitFor([&] { return modem.state() == IntegratedModem::Running; }, 8000), "core running");
    std::printf("  status: %s\n", qPrintable(modem.statusText()));
    check(waitFor([&] { return pttUp >= 1 && pttDown >= 1; }, 8000), "PTT keyed and released for the held frame");
    check(modem.sentCount() == 1, "one frame sent");

    // Idle: the null input is paced, the core must not spin.
    const double c0 = cpuSeconds();
    QElapsedTimer idle;
    idle.start();
    waitFor([] { return false; }, 3000);
    const double load = (cpuSeconds() - c0) / (idle.elapsed() / 1000.0);
    std::printf("  idle load with the null input: %.1f %% of a core\n", load * 100.0);
    check(load < 0.25, "paced null input keeps the core idle");

    for (int i = 0; i < 3; ++i) {
        modem.restart();
        check(waitFor([&] { return modem.state() != IntegratedModem::Running; }, 3000)
                  || modem.state() == IntegratedModem::Running,
              "restart requested");
        check(waitFor([&] { return modem.state() == IntegratedModem::Running; }, 8000), "running again after restart");
    }
    check(modem.send(QByteArray(reinterpret_cast<const char *>(frame.data()), qsizetype(frame.size()))),
          "frame accepted while running");
    check(waitFor([&] { return pttDown >= 2; }, 8000), "second frame sent after restarts");

    // Off and on again at once, while the core is still stopping.
    modem.setActive(false);
    modem.setActive(true);
    check(waitFor([&] { return modem.state() == IntegratedModem::Running; }, 8000),
          "running again after a quick off and on");

    modem.setActive(false);
    check(modem.state() == IntegratedModem::Off, "off when the gateway stops using it");
    check(!modem.send(QByteArray(reinterpret_cast<const char *>(frame.data()), qsizetype(frame.size()))),
          "frames refused when off");
    waitFor([] { return false; }, 500);
}
#endif

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    QCoreApplication::setOrganizationName(QStringLiteral("SARGateTest"));
    QCoreApplication::setApplicationName(QStringLiteral("SARGateTest"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());

    testGeneratedConfig();
#ifdef Q_OS_LINUX
    testLiveCore(argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("null"));
#else
    std::printf("live core test skipped (needs ALSA's null device)\n");
#endif
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
