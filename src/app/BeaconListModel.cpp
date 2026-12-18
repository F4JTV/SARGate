// SPDX-License-Identifier: GPL-3.0-or-later
#include "BeaconListModel.h"

#include "FieldNames.h"
#include "../core/Geo.h"

#include <QCoreApplication>
#include <QLocale>
#include <QVariantList>

namespace sargate {

namespace {

QString qs(const std::string &s)
{
    return QString::fromStdString(s);
}

QString timeText(const QDateTime &t)
{
    return t.toString(QStringLiteral("HH:mm:ss'Z'"));
}

} // namespace

BeaconListModel::BeaconListModel(QObject *parent) : QAbstractListModel(parent) {}

int BeaconListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> BeaconListModel::roleNames() const
{
    return {
        {HexIdRole, "hexId"},
        {KindTagRole, "kindTag"},
        {KindNameRole, "kindName"},
        {ProtocolRole, "protocol"},
        {CountryRole, "country"},
        {CountryIsoRole, "countryIso"},
        {IdentificationRole, "identification"},
        {HasPositionRole, "hasPosition"},
        {LatitudeRole, "latitude"},
        {LongitudeRole, "longitude"},
        {PositionTextRole, "positionText"},
        {PositionResolutionRole, "positionResolution"},
        {FirstSeenRole, "firstSeen"},
        {LastSeenRole, "lastSeen"},
        {FrameCountRole, "frameCount"},
        {SelfTestRole, "selfTest"},
        {TestProtocolRole, "testProtocol"},
        {CorrectedRole, "corrected"},
        {QualityRole, "quality"},
        {ChainRole, "chain"},
        {HomingRole, "homing"},
        {RelayStateRole, "relayState"},
        {RelayTextRole, "relayText"},
        {ObjectNameRole, "objectName"},
        {ConfirmedRole, "confirmed"},
    };
}

QVariant BeaconListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count())
        return {};
    const Row &r = m_rows[static_cast<size_t>(index.row())];
    const core::Beacon406 &b = r.last.beacon;
    switch (role) {
    case HexIdRole: return qs(b.hexId15);
    case KindTagRole: return QString::fromLatin1(core::beaconKindTag(b.kind));
    case KindNameRole: return trField(core::beaconKindName(b.kind));
    case ProtocolRole: return trProtocol(b.protocolName);
    case CountryRole: return qs(b.countryName);
    case CountryIsoRole: return qs(b.countryIso);
    case IdentificationRole: return trIdentification(b.identification);
    case HasPositionRole: return b.hasPosition;
    case LatitudeRole: return b.latitude;
    case LongitudeRole: return b.longitude;
    case PositionTextRole: return formatPosition(b);
    case PositionResolutionRole: return trField(b.positionResolution);
    case FirstSeenRole: return timeText(r.firstSeen);
    case LastSeenRole: return timeText(r.last.utc);
    case FrameCountRole: return r.frames;
    case SelfTestRole: return b.selfTest;
    case TestProtocolRole: return b.testProtocol;
    case CorrectedRole: return r.last.frame.bch1Corrected + r.last.frame.bch2Corrected;
    case QualityRole: return r.last.frame.qualityDb;
    case ChainRole: return r.chainName;
    case HomingRole: return b.homing;
    case RelayStateRole: return static_cast<int>(r.relay.state);
    case RelayTextRole: return r.relay.text;
    case ObjectNameRole: return r.relay.objectName;
    case ConfirmedRole: return r.last.confirmed;
    default: return {};
    }
}

int BeaconListModel::indexOf(const QString &hexId) const
{
    const std::string id = hexId.toStdString();
    for (size_t i = 0; i < m_rows.size(); ++i)
        if (m_rows[i].last.beacon.hexId15 == id)
            return static_cast<int>(i);
    return -1;
}

void BeaconListModel::update(const BeaconEvent &event, const RelayResult &relay, const QString &chainName)
{
    const int at = indexOf(qs(event.beacon.hexId15));
    if (at < 0) {
        beginInsertRows(QModelIndex(), 0, 0);
        Row r;
        r.last = event;
        r.relay = relay;
        r.chainName = chainName;
        r.firstSeen = event.utc;
        r.frames = 1;
        m_rows.insert(m_rows.begin(), std::move(r));
        endInsertRows();
        emit countChanged();
        return;
    }
    Row &r = m_rows[static_cast<size_t>(at)];
    r.last = event;
    r.relay = relay;
    r.chainName = chainName;
    ++r.frames;
    if (at > 0) {
        beginMoveRows(QModelIndex(), at, at, QModelIndex(), 0);
        Row moved = std::move(m_rows[static_cast<size_t>(at)]);
        m_rows.erase(m_rows.begin() + at);
        m_rows.insert(m_rows.begin(), std::move(moved));
        endMoveRows();
    }
    emit dataChanged(index(0), index(0));
}

void BeaconListModel::clear()
{
    if (m_rows.empty())
        return;
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countChanged();
}

void BeaconListModel::setPositionFormat(int format)
{
    if (format < 0 || format >= core::kCoordFormatCount || format == m_positionFormat)
        return;
    m_positionFormat = format;
    refreshPositions();
}

void BeaconListModel::refreshPositions()
{
    if (!m_rows.empty())
        emit dataChanged(index(0), index(count() - 1), {PositionTextRole});
}

QString BeaconListModel::formatPosition(const core::Beacon406 &b) const
{
    if (!b.hasPosition)
        return QCoreApplication::translate("BeaconListModel", "No encoded position");
    // Decimal separator of the interface language (UiSettings sets the default locale).
    const QString dp = QLocale().decimalPoint();
    const char sep = dp == QStringLiteral(",") ? ',' : '.';
    return qs(core::formatPosition(b.latitude, b.longitude, static_cast<core::CoordFormat>(m_positionFormat), sep));
}

QVariantMap BeaconListModel::details(const QString &hexId) const
{
    const int at = indexOf(hexId);
    if (at < 0)
        return {};
    const QModelIndex idx = index(at);
    QVariantMap m;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.cbegin(); it != roles.cend(); ++it)
        m.insert(QString::fromLatin1(it.value()), data(idx, it.key()));

    const Row &r = m_rows[static_cast<size_t>(at)];
    const core::Beacon406 &b = r.last.beacon;
    m.insert(QStringLiteral("hexMessage"), qs(b.hexMessage));
    m.insert(QStringLiteral("mmsi"), qs(b.mmsi));
    m.insert(QStringLiteral("longMessage"), b.longMessage);
    m.insert(QStringLiteral("bch1"), r.last.frame.bch1Corrected);
    m.insert(QStringLiteral("bch2"), r.last.frame.bch2Corrected);
    m.insert(QStringLiteral("inverted"), r.last.frame.inverted);
    m.insert(QStringLiteral("positionSource"), b.positionSource);
    m.insert(QStringLiteral("coarse"), b.coarsePositionOnly);
    m.insert(QStringLiteral("latDecimal"), QString::number(b.latitude, 'f', 5));
    m.insert(QStringLiteral("lonDecimal"), QString::number(b.longitude, 'f', 5));

    QVariantList fields;
    for (const core::Field406 &f : b.fields) {
        QVariantMap fm;
        fm.insert(QStringLiteral("name"), trField(f.name));
        fm.insert(QStringLiteral("bits"), f.first == f.last ? QString::number(f.first)
                                                            : QStringLiteral("%1-%2").arg(f.first).arg(f.last));
        fm.insert(QStringLiteral("value"), trField(f.value));
        fm.insert(QStringLiteral("group"), qs(f.group));
        fields.append(fm);
    }
    m.insert(QStringLiteral("fields"), fields);
    return m;
}

} // namespace sargate
