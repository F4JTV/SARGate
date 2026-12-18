// SPDX-License-Identifier: GPL-3.0-or-later
// Translation of the decoder's English field names and values (the core is
// Qt-free, so its strings are listed here for lupdate, context "Field406").
#include "FieldNames.h"

#include <QCoreApplication>
#include <QStringList>

namespace sargate {

namespace {

// Field names, fixed values and protocol names produced by core/Message406.cpp.
[[maybe_unused]] const char *const kFieldStrings[] = {
    QT_TRANSLATE_NOOP("Field406", "None"),
    QT_TRANSLATE_NOOP("Field406", "121.5 MHz"),
    QT_TRANSLATE_NOOP("Field406", "9 GHz SART"),
    QT_TRANSLATE_NOOP("Field406", "Other"),
    QT_TRANSLATE_NOOP("Field406", "Auxiliary radio-locating device"),
    QT_TRANSLATE_NOOP("Field406", "Unknown"),
    QT_TRANSLATE_NOOP("Field406", "Bit sync"),
    QT_TRANSLATE_NOOP("Field406", "15 x 1"),
    QT_TRANSLATE_NOOP("Field406", "Frame sync"),
    QT_TRANSLATE_NOOP("Field406", "Self-test (011010000)"),
    QT_TRANSLATE_NOOP("Field406", "Normal (000101111)"),
    QT_TRANSLATE_NOOP("Field406", "Format flag"),
    QT_TRANSLATE_NOOP("Field406", "Long message"),
    QT_TRANSLATE_NOOP("Field406", "Short message"),
    QT_TRANSLATE_NOOP("Field406", "Protocol flag"),
    QT_TRANSLATE_NOOP("Field406", "User protocol"),
    QT_TRANSLATE_NOOP("Field406", "Location protocol"),
    QT_TRANSLATE_NOOP("Field406", "Country code"),
    QT_TRANSLATE_NOOP("Field406", "Unknown location protocol"),
    QT_TRANSLATE_NOOP("Field406", "Protocol code"),
    QT_TRANSLATE_NOOP("Field406", "Data"),
    QT_TRANSLATE_NOOP("Field406", "BCH-1"),
    QT_TRANSLATE_NOOP("Field406", "Valid"),
    QT_TRANSLATE_NOOP("Field406", "PDF-2"),
    QT_TRANSLATE_NOOP("Field406", "BCH-2"),
    QT_TRANSLATE_NOOP("Field406", "EPIRB - MMSI"),
    QT_TRANSLATE_NOOP("Field406", "ELT - 24-bit aircraft address"),
    QT_TRANSLATE_NOOP("Field406", "ELT - serial"),
    QT_TRANSLATE_NOOP("Field406", "ELT - aircraft operator designator"),
    QT_TRANSLATE_NOOP("Field406", "EPIRB - serial"),
    QT_TRANSLATE_NOOP("Field406", "PLB - serial"),
    QT_TRANSLATE_NOOP("Field406", "Ship security (SSAS)"),
    QT_TRANSLATE_NOOP("Field406", "Standard location test"),
    QT_TRANSLATE_NOOP("Field406", "Standard location: "),
    QT_TRANSLATE_NOOP("Field406", "MMSI (last 6 digits)"),
    QT_TRANSLATE_NOOP("Field406", "Specific beacon number"),
    QT_TRANSLATE_NOOP("Field406", "Spare"),
    QT_TRANSLATE_NOOP("Field406", "Aircraft 24-bit address"),
    QT_TRANSLATE_NOOP("Field406", "Aircraft operator designator"),
    QT_TRANSLATE_NOOP("Field406", "Serial number"),
    QT_TRANSLATE_NOOP("Field406", "C/S type approval certificate"),
    QT_TRANSLATE_NOOP("Field406", "Test data"),
    QT_TRANSLATE_NOOP("Field406", "Latitude (coarse)"),
    QT_TRANSLATE_NOOP("Field406", "Default (no position)"),
    QT_TRANSLATE_NOOP("Field406", "Longitude (coarse)"),
    QT_TRANSLATE_NOOP("Field406", "Fixed (1101)"),
    QT_TRANSLATE_NOOP("Field406", "Position data source"),
    QT_TRANSLATE_NOOP("Field406", "Internal navigation device"),
    QT_TRANSLATE_NOOP("Field406", "External navigation device"),
    QT_TRANSLATE_NOOP("Field406", "121.5 MHz homing"),
    QT_TRANSLATE_NOOP("Field406", "Yes"),
    QT_TRANSLATE_NOOP("Field406", "No"),
    QT_TRANSLATE_NOOP("Field406", "Latitude offset"),
    QT_TRANSLATE_NOOP("Field406", "Default (no offset)"),
    QT_TRANSLATE_NOOP("Field406", "Longitude offset"),
    QT_TRANSLATE_NOOP("Field406", "4 seconds"),
    QT_TRANSLATE_NOOP("Field406", "15 minutes"),
    QT_TRANSLATE_NOOP("Field406", "National ELT"),
    QT_TRANSLATE_NOOP("Field406", "National EPIRB"),
    QT_TRANSLATE_NOOP("Field406", "National PLB"),
    QT_TRANSLATE_NOOP("Field406", "National location test"),
    QT_TRANSLATE_NOOP("Field406", "National location: "),
    QT_TRANSLATE_NOOP("Field406", "National ID"),
    QT_TRANSLATE_NOOP("Field406", "Latitude"),
    QT_TRANSLATE_NOOP("Field406", "Longitude"),
    QT_TRANSLATE_NOOP("Field406", "Fixed (110)"),
    QT_TRANSLATE_NOOP("Field406", "Additional data flag"),
    QT_TRANSLATE_NOOP("Field406", "Position offset"),
    QT_TRANSLATE_NOOP("Field406", "National use"),
    QT_TRANSLATE_NOOP("Field406", "Additional beacon ID"),
    QT_TRANSLATE_NOOP("Field406", "2 minutes"),
    QT_TRANSLATE_NOOP("Field406", "ELT"),
    QT_TRANSLATE_NOOP("Field406", "EPIRB"),
    QT_TRANSLATE_NOOP("Field406", "PLB"),
    QT_TRANSLATE_NOOP("Field406", "Test"),
    QT_TRANSLATE_NOOP("Field406", "RLS location: "),
    QT_TRANSLATE_NOOP("Field406", "Return-link service (RLS)"),
    QT_TRANSLATE_NOOP("Field406", "Beacon type"),
    QT_TRANSLATE_NOOP("Field406", "MMSI option"),
    QT_TRANSLATE_NOOP("Field406", "TAC or national RLS number"),
    QT_TRANSLATE_NOOP("Field406", "ELT(DT) location"),
    QT_TRANSLATE_NOOP("Field406", "ELT(DT) - distress tracking"),
    QT_TRANSLATE_NOOP("Field406", "24-bit aircraft address"),
    QT_TRANSLATE_NOOP("Field406", "Operator designator and serial"),
    QT_TRANSLATE_NOOP("Field406", "TAC and serial"),
    QT_TRANSLATE_NOOP("Field406", "Reserved"),
    QT_TRANSLATE_NOOP("Field406", "Identity type"),
    QT_TRANSLATE_NOOP("Field406", "ELT(DT) location test"),
    QT_TRANSLATE_NOOP("Field406", "Identity"),
    QT_TRANSLATE_NOOP("Field406", "Cancellation"),
    QT_TRANSLATE_NOOP("Field406", "RLM request capability"),
    QT_TRANSLATE_NOOP("Field406", "RLM feedback"),
    QT_TRANSLATE_NOOP("Field406", "Galileo"),
    QT_TRANSLATE_NOOP("Field406", "GLONASS"),
    QT_TRANSLATE_NOOP("Field406", "RLS provider"),
    QT_TRANSLATE_NOOP("Field406", "Manual"),
    QT_TRANSLATE_NOOP("Field406", "Automatic (beacon)"),
    QT_TRANSLATE_NOOP("Field406", "Automatic (external)"),
    QT_TRANSLATE_NOOP("Field406", "Means of activation"),
    QT_TRANSLATE_NOOP("Field406", "Altitude"),
    QT_TRANSLATE_NOOP("Field406", "Not available"),
    QT_TRANSLATE_NOOP("Field406", "Location freshness"),
    QT_TRANSLATE_NOOP("Field406", "Rotating field"),
    QT_TRANSLATE_NOOP("Field406", "Rotating field type"),
    QT_TRANSLATE_NOOP("Field406", "Operator designator"),
    QT_TRANSLATE_NOOP("Field406", "30 minutes"),
    QT_TRANSLATE_NOOP("Field406", "User-location: "),
    QT_TRANSLATE_NOOP("Field406", "User: "),
    QT_TRANSLATE_NOOP("Field406", "Maritime (MMSI / call sign)"),
    QT_TRANSLATE_NOOP("Field406", "Maritime user"),
    QT_TRANSLATE_NOOP("Field406", "Radio call sign"),
    QT_TRANSLATE_NOOP("Field406", "Radio call sign user"),
    QT_TRANSLATE_NOOP("Field406", "Aviation (registration)"),
    QT_TRANSLATE_NOOP("Field406", "Aviation user"),
    QT_TRANSLATE_NOOP("Field406", "Aircraft registration"),
    QT_TRANSLATE_NOOP("Field406", "ELT number"),
    QT_TRANSLATE_NOOP("Field406", "Serial user"),
    QT_TRANSLATE_NOOP("Field406", "ELT with serial number"),
    QT_TRANSLATE_NOOP("Field406", "ELT with operator designator and serial"),
    QT_TRANSLATE_NOOP("Field406", "Float-free EPIRB with serial number"),
    QT_TRANSLATE_NOOP("Field406", "ELT with 24-bit aircraft address"),
    QT_TRANSLATE_NOOP("Field406", "Non float-free EPIRB with serial number"),
    QT_TRANSLATE_NOOP("Field406", "PLB with serial number"),
    QT_TRANSLATE_NOOP("Field406", "Serial - "),
    QT_TRANSLATE_NOOP("Field406", "C/S certificate flag"),
    QT_TRANSLATE_NOOP("Field406", "TAC in bits 74-83"),
    QT_TRANSLATE_NOOP("Field406", "Additional ELT number"),
    QT_TRANSLATE_NOOP("Field406", "Test user"),
    QT_TRANSLATE_NOOP("Field406", "User: Orbitography"),
    QT_TRANSLATE_NOOP("Field406", "Orbitography"),
    QT_TRANSLATE_NOOP("Field406", "Orbitography data"),
    QT_TRANSLATE_NOOP("Field406", "Orbitography beacon"),
    QT_TRANSLATE_NOOP("Field406", "User: National"),
    QT_TRANSLATE_NOOP("Field406", "National user"),
    QT_TRANSLATE_NOOP("Field406", "User: Spare protocol"),
    QT_TRANSLATE_NOOP("Field406", "Spare (101)"),
    QT_TRANSLATE_NOOP("Field406", "4 minutes"),
    QT_TRANSLATE_NOOP("Field406", "Non-protected data field"),
    QT_TRANSLATE_NOOP("Field406", "Ship security alert"),
    QT_TRANSLATE_NOOP("Field406", "Test beacon"),
    QT_TRANSLATE_NOOP("Field406", "National"),
};

// Words of the identification summaries ("MMSI 227006789, beacon 3").
const char *const kIdentTokens[] = {
    QT_TRANSLATE_NOOP("Field406", ", beacon "),
    QT_TRANSLATE_NOOP("Field406", "Aircraft address "),
    QT_TRANSLATE_NOOP("Field406", "Operator "),
    QT_TRANSLATE_NOOP("Field406", "Call sign "),
    QT_TRANSLATE_NOOP("Field406", "Registration "),
    QT_TRANSLATE_NOOP("Field406", "Test data "),
    QT_TRANSLATE_NOOP("Field406", "National ID "),
    QT_TRANSLATE_NOOP("Field406", "S/N "),
    QT_TRANSLATE_NOOP("Field406", "National data "),
    QT_TRANSLATE_NOOP("Field406", "Identity "),
};

QString fieldTr(const char *s)
{
    return QCoreApplication::translate("Field406", s);
}

} // namespace

QString trField(const std::string &text)
{
    if (text.empty())
        return {};
    return fieldTr(text.c_str());
}

QString trProtocol(const std::string &text)
{
    // "Standard location: EPIRB - MMSI", "User-location: Serial - PLB with serial number"
    const QString s = QString::fromStdString(text);
    const int colon = s.indexOf(QStringLiteral(": "));
    if (colon < 0)
        return trField(text);
    const QString prefix = s.left(colon + 2);
    QString rest = s.mid(colon + 2);
    QString restTr;
    if (rest.startsWith(QStringLiteral("Serial - ")))
        restTr = fieldTr("Serial - ") + fieldTr(rest.mid(9).toUtf8().constData());
    else
        restTr = fieldTr(rest.toUtf8().constData());
    return fieldTr(prefix.toUtf8().constData()) + restTr;
}

QString trIdentification(const std::string &text)
{
    QString s = QString::fromStdString(text);
    for (const char *token : kIdentTokens) {
        const QString from = QString::fromLatin1(token);
        const QString to = fieldTr(token);
        if (from != to)
            s.replace(from, to);
    }
    return s;
}

} // namespace sargate
