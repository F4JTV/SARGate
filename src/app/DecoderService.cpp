// SPDX-License-Identifier: GPL-3.0-or-later
#include "DecoderService.h"

#include "AppLog.h"
#include "AprsGateway.h"
#include "FieldNames.h"

namespace sargate {

namespace {

constexpr qint64 kConfirmWindowSec = 3600;

QString chainLabel(unsigned mask, int best)
{
    QStringList names;
    for (int c = 0; c < core::kChainCount; ++c)
        if ((mask >> c) & 1u)
            names << QString::fromUtf8(core::chainName(c));
    if (names.isEmpty())
        return QString::fromUtf8(core::chainName(best));
    return names.join(QStringLiteral(" + "));
}

} // namespace

DecoderService::DecoderService(AppLog *log, AprsGateway *gateway, QObject *parent)
    : QObject(parent), m_log(log), m_gateway(gateway)
{
}

QVariantList DecoderService::chainFrames() const
{
    QVariantList l;
    for (int c = 0; c < core::kChainCount; ++c)
        l.append(m_chainFrames[c]);
    return l;
}

void DecoderService::clear()
{
    m_model.clear();
    m_frames = 0;
    for (int &n : m_chainFrames)
        n = 0;
    m_messages.clear();
    m_lastHexId.clear();
    m_lastSummary.clear();
    m_lastTime.clear();
    emit framesChanged();
}

void DecoderService::onFrame(const FrameEvent &event)
{
    BeaconEvent ev;
    ev.frame = event.frame;
    ev.utc = event.utc;
    ev.beacon = core::parse406(event.frame.bits, event.frame.selfTest);
    const core::Beacon406 &b = ev.beacon;

    // A frame that needed corrections is trusted once the very same message
    // has already been received (beacons repeat it every 50 s or so).
    const QString key = QString::fromStdString(b.hexMessage) + (b.selfTest ? QStringLiteral("/S") : QString());
    const int corrections = event.frame.bch1Corrected + event.frame.bch2Corrected;
    const auto seen = m_messages.constFind(key);
    const bool seenBefore = seen != m_messages.constEnd() && seen.value().secsTo(event.utc) <= kConfirmWindowSec;
    ev.confirmed = corrections == 0 || seenBefore;
    m_messages.insert(key, event.utc);
    if (m_messages.size() > 5000)
        m_messages.clear();

    const QString hexId = QString::fromStdString(b.hexId15);
    const bool isNew = m_model.details(hexId).isEmpty();

    ++m_frames;
    for (int c = 0; c < core::kChainCount; ++c)
        if ((event.frame.chainMask >> c) & 1u)
            ++m_chainFrames[c];

    const RelayResult relay = m_gateway->relay(ev);
    const QString chain = chainLabel(event.frame.chainMask, event.frame.chain);
    m_model.update(ev, relay, chain);

    QString what = QString::fromLatin1(core::beaconKindTag(b.kind)) + QLatin1Char(' ')
                   + trIdentification(b.identification);
    if (b.selfTest)
        what += tr(" [self-test]");
    const QString pos = b.hasPosition ? m_model.formatPosition(b) : tr("no position");
    m_lastHexId = hexId;
    m_lastSummary = what;
    m_lastTime = event.utc.toString(QStringLiteral("HH:mm:ss'Z'"));
    m_log->info(tr("406 frame %1 (%2) - %3 - BCH %4+%5 - %6")
                    .arg(hexId, what, pos)
                    .arg(event.frame.bch1Corrected)
                    .arg(event.frame.bch2Corrected)
                    .arg(chain));
    if (!relay.text.isEmpty())
        m_log->info(QStringLiteral("APRS %1: %2").arg(hexId, relay.text));
    emit framesChanged();
    emit beaconHeard(hexId, isNew);
}

} // namespace sargate
