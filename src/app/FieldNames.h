// SPDX-License-Identifier: GPL-3.0-or-later
// Translation helpers for the decoder output (see FieldNames.cpp).
#pragma once

#include <QString>

#include <string>

namespace sargate {

QString trField(const std::string &text);
QString trProtocol(const std::string &text);
QString trIdentification(const std::string &text);

} // namespace sargate
