// SPDX-License-Identifier: GPL-3.0-or-later
// One row per beacon (15 Hex ID), most recently heard first.
#pragma once

#include "Types.h"

#include <QAbstractListModel>
#include <QVariantMap>

#include <vector>

namespace sargate {

class BeaconListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        HexIdRole = Qt::UserRole + 1,
        KindTagRole,
        KindNameRole,
        ProtocolRole,
        CountryRole,
        CountryIsoRole,
        IdentificationRole,
        HasPositionRole,
        LatitudeRole,
        LongitudeRole,
        PositionTextRole,
        PositionResolutionRole,
        FirstSeenRole,
        LastSeenRole,
        FrameCountRole,
        SelfTestRole,
        TestProtocolRole,
        CorrectedRole,
        QualityRole,
        ChainRole,
        HomingRole,
        RelayStateRole,
        RelayTextRole,
        ObjectNameRole,
        ConfirmedRole
    };
    Q_ENUM(Role)

    explicit BeaconListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_rows.size()); }

    void update(const BeaconEvent &event, const RelayResult &relay, const QString &chainName);
    void clear();

    // Display format of the positions (core::CoordFormat), see UiSettings.
    void setPositionFormat(int format);
    // Re-renders the positions (format or decimal separator changed).
    void refreshPositions();
    QString formatPosition(const core::Beacon406 &beacon) const;

    // Full details of a beacon for the detail panel (empty map if unknown).
    Q_INVOKABLE QVariantMap details(const QString &hexId) const;

signals:
    void countChanged();

private:
    struct Row {
        BeaconEvent last;
        RelayResult relay;
        QString chainName;
        QDateTime firstSeen;
        int frames = 0;
    };
    int indexOf(const QString &hexId) const;

    std::vector<Row> m_rows;
    int m_positionFormat = 0;
};

} // namespace sargate
