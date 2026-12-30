/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "retcode.h"

#ifndef NO_QT_SUPPORT
#include <QString>
#endif

using namespace muse;

#ifndef NO_QT_SUPPORT
RetCode::operator QVariant() const
{
    return QVariant::fromValue(QString::fromUtf8(value().data(), static_cast<int>(value().size())));
}

RetCode RetCode::fromQVariant(const QVariant& var)
{
    if (var.typeId() == QMetaType::QString) {
        const QByteArray utf8 = var.toString().toUtf8();
        const std::string_view str(utf8.constData(), static_cast<size_t>(utf8.size()));
        if (!str.empty()) {
            return RetCode(str);
        }
        return RetCode();
    }

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    if (var.canConvert<int>()) {
        return RetCode(var.toInt());
    }
#endif
    return RetCode();
}

#endif
