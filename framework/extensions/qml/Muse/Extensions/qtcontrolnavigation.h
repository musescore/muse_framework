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

#pragma once

#include <QPointer>
#include <QQuickItem>

#include "ui/qml/Muse/Ui/navigationcontrol.h"

namespace muse::extensions {
//! NOTE Extensions can use the standard Qt Quick Controls, which know nothing about our
//! keyboard navigation and accessibility. This class represents such a control in both.
class QtControlNavigation : public ui::NavigationControl
{
    Q_OBJECT

public:
    //! Returns nullptr if the item is not a supported Qt Quick control
    static QtControlNavigation* create(QQuickItem* item, const modularity::ContextPtr& iocCtx);

    void setActive(bool arg) override;
    void onEvent(EventPtr e) override;
    void trigger() override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void sync();
    void onItemActiveFocusChanged();

private:
    enum class Type {
        Unknown,
        Button,
        CheckBox,
        RadioButton,
        ComboBox,
        TextInput,
        SpinBox,
        Slider
    };

    QtControlNavigation(QQuickItem* item, Type type, const modularity::ContextPtr& iocCtx);

    static Type controlType(const QQuickItem* item);

    QString accessibleName() const;
    void changeValue(bool increase);

    QPointer<QQuickItem> m_item;
    Type m_type = Type::Unknown;
};
}
