// SPDX-License-Identifier: GPL-3.0-or-later
// Interprets the frames coming from the audio thread, keeps the beacon list
// and hands each beacon to the APRS gateway. Exposed to QML as "Decoder".
#pragma once

#include "BeaconListModel.h"
#include "Types.h"

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

namespace sargate {

class AppLog;
class AprsGateway;

class DecoderService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(sargate::BeaconListModel *beacons READ beacons CONSTANT)
    Q_PROPERTY(int frameCount READ frameCount NOTIFY framesChanged)
    Q_PROPERTY(QVariantList chainFrames READ chainFrames NOTIFY framesChanged)
    Q_PROPERTY(QString lastHexId READ lastHexId NOTIFY framesChanged)
    Q_PROPERTY(QString lastSummary READ lastSummary NOTIFY framesChanged)
    Q_PROPERTY(QString lastTime READ lastTime NOTIFY framesChanged)

public:
    DecoderService(AppLog *log, AprsGateway *gateway, QObject *parent = nullptr);

    BeaconListModel *beacons() { return &m_model; }
    int frameCount() const { return m_frames; }
    QVariantList chainFrames() const;
    QString lastHexId() const { return m_lastHexId; }
    QString lastSummary() const { return m_lastSummary; }
    QString lastTime() const { return m_lastTime; }

    Q_INVOKABLE void clear();

public slots:
    void onFrame(const sargate::FrameEvent &event);

signals:
    void framesChanged();
    void beaconHeard(const QString &hexId, bool newBeacon);

private:
    AppLog *m_log;
    AprsGateway *m_gateway;
    BeaconListModel m_model;
    int m_frames = 0;
    int m_chainFrames[core::kChainCount] = {};
    // Exact messages already received, for the confirmation of corrected frames.
    QHash<QString, QDateTime> m_messages;
    QString m_lastHexId;
    QString m_lastSummary;
    QString m_lastTime;
};

} // namespace sargate
