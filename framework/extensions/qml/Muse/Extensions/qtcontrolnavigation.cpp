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
#include "qtcontrolnavigation.h"

#include <algorithm>
#include <vector>

#include <QKeyEvent>
#include <QMetaProperty>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlProperty>

using namespace muse::extensions;
using namespace muse::ui;

QtControlNavigation* QtControlNavigation::create(QQuickItem* item, const modularity::ContextPtr& iocCtx)
{
    const Type type = controlType(item);
    if (type == Type::Unknown) {
        return nullptr;
    }

    return new QtControlNavigation(item, type, iocCtx);
}

QtControlNavigation::Type QtControlNavigation::controlType(const QQuickItem* item)
{
    //! NOTE The C++ classes of Qt Quick Controls are private, so we recognize them by name.
    //! The order matters: more specific classes must come before their base classes.
    static const std::vector<std::pair<const char*, Type> > TYPES = {
        { "QQuickCheckBox", Type::CheckBox },
        { "QQuickSwitch", Type::CheckBox },
        { "QQuickCheckDelegate", Type::CheckBox },
        { "QQuickSwitchDelegate", Type::CheckBox },
        { "QQuickRadioButton", Type::RadioButton },
        { "QQuickRadioDelegate", Type::RadioButton },
        { "QQuickAbstractButton", Type::Button },
        { "QQuickComboBox", Type::ComboBox },
        { "QQuickTextField", Type::TextInput },
        { "QQuickTextArea", Type::TextInput },
        { "QQuickSpinBox", Type::SpinBox },
        { "QQuickSlider", Type::Slider },
    };

    for (const auto& [className, type] : TYPES) {
        if (item->inherits(className)) {
            return type;
        }
    }

    return Type::Unknown;
}

//! NOTE The name that the author of the extension gave to the control, if any
static QQmlProperty attachedNameProperty(QQuickItem* item)
{
    return QQmlProperty(item, "Accessible.name", qmlContext(item));
}

static bool isPassword(const QQuickItem* item)
{
    return item->property("echoMode").toInt() != 0; // TextInput.Normal
}

//! NOTE The displayText of a password is what is on the screen, usually dots
static QString visibleText(const QQuickItem* item)
{
    return item->property(isPassword(item) ? "displayText" : "text").toString();
}

QtControlNavigation::QtControlNavigation(QQuickItem* item, Type type, const modularity::ContextPtr& iocCtx)
    : NavigationControl(iocCtx, item), m_item(item), m_type(type)
{
    setName(item->objectName().isEmpty() ? QString(item->metaObject()->className()) : item->objectName());

    MUAccessible::Role role = MUAccessible::Button;
    switch (type) {
    case Type::CheckBox: role = MUAccessible::CheckBox;
        break;
    case Type::RadioButton: role = MUAccessible::RadioButton;
        break;
    case Type::ComboBox: role = MUAccessible::ComboBox;
        break;
    case Type::TextInput: role = MUAccessible::EditableText;
        break;
    case Type::SpinBox: role = MUAccessible::SpinBox;
        break;
    case Type::Slider: role = MUAccessible::Range;
        break;
    case Type::Button:
    case Type::Unknown:
        break;
    }
    accessible()->setRole(role);
    accessible()->setVisualItem(item);

    static const char* const SYNCED_PROPERTIES[] = {
        "enabled", "visible", "text", "placeholderText", "echoMode", "checked", "displayText", "value",
        "from", "to", "stepSize", "cursorPosition", "selectionStart", "selectionEnd", "selectedText"
    };

    const QMetaMethod syncSlot = metaObject()->method(metaObject()->indexOfSlot("sync()"));
    for (const char* name : SYNCED_PROPERTIES) {
        const QMetaProperty property = item->metaObject()->property(item->metaObject()->indexOfProperty(name));
        if (property.isValid() && property.hasNotifySignal()) {
            connect(item, property.notifySignal(), this, syncSlot, Qt::UniqueConnection);
        }
    }

    attachedNameProperty(item).connectNotifySignal(this, SLOT(sync()));

    if (type == Type::TextInput) {
        item->installEventFilter(this);
    }

    connect(item, &QQuickItem::activeFocusChanged, this, &QtControlNavigation::onItemActiveFocusChanged);

    sync();
    componentComplete();
}

bool QtControlNavigation::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Tab || key == Qt::Key_Backtab) {
            //! NOTE A TextArea would insert a tab character, and the user couldn't leave it using the keyboard
            event->ignore();
            return true;
        }
    }

    return NavigationControl::eventFilter(watched, event);
}

void QtControlNavigation::sync()
{
    if (!m_item) {
        return;
    }

    AbstractNavigation::setEnabled(m_item->isEnabled() && m_item->isVisible());

    AccessibleItem* a = accessible();
    a->setName(accessibleName());

    switch (m_type) {
    case Type::CheckBox:
    case Type::RadioButton:
        a->set_checked(m_item->property("checked").toBool());
        break;
    case Type::TextInput:
        a->setText(visibleText(m_item));
        a->setSelectedText(isPassword(m_item) ? QString() : m_item->property("selectedText").toString());
        a->setSelectionStart(m_item->property("selectionStart").toInt());
        a->setSelectionEnd(m_item->property("selectionEnd").toInt());
        a->setCursorPosition(m_item->property("cursorPosition").toInt());
        break;
    case Type::SpinBox:
        a->setValue(m_item->property("displayText"));
        break;
    case Type::Slider: {
        const double from = m_item->property("from").toDouble();
        const double to = m_item->property("to").toDouble();
        a->setValue(m_item->property("value"));
        a->setMinimumValue(std::min(from, to));
        a->setMaximumValue(std::max(from, to));
        a->setStepSize(m_item->property("stepSize"));
    } break;
    case Type::Button:
    case Type::ComboBox:
    case Type::Unknown:
        break;
    }
}

QString QtControlNavigation::accessibleName() const
{
    QStringList parts;

    const QString attachedName = attachedNameProperty(m_item).read().toString();
    if (!attachedName.isEmpty()) {
        parts << attachedName;
    }

    switch (m_type) {
    case Type::ComboBox:
    case Type::SpinBox:
        parts << m_item->property("displayText").toString();
        break;
    case Type::TextInput: {
        const QString text = visibleText(m_item);
        parts << (text.isEmpty() ? m_item->property("placeholderText").toString() : text);
    } break;
    case Type::Slider:
        break;
    default:
        if (parts.isEmpty()) {
            //! NOTE Remove the mnemonic markers
            parts << m_item->property("text").toString().remove('&');
        }
        break;
    }

    parts.removeAll(QString());
    //! NOTE Without a name from the author, Qt may use the text of the control as Accessible.name
    parts.removeDuplicates();
    return parts.join(' ');
}

void QtControlNavigation::setActive(bool arg)
{
    NavigationControl::setActive(arg);

    if (!m_item || m_item->hasActiveFocus() == arg) {
        return;
    }

    if (arg) {
        m_item->forceActiveFocus(Qt::TabFocusReason);
    } else {
        //! NOTE Our own controls don't take the focus, so the item would still get the keys meant for them
        m_item->setFocus(false);
    }
}

void QtControlNavigation::onItemActiveFocusChanged()
{
    if (m_item && m_item->hasActiveFocus() && !active()) {
        requestActiveByInteraction();
    }
}

void QtControlNavigation::trigger()
{
    NavigationControl::trigger();

    if (!m_item || !enabled()) {
        return;
    }

    switch (m_type) {
    case Type::Button:
    case Type::CheckBox:
    case Type::RadioButton:
        QMetaObject::invokeMethod(m_item, "click");
        notifyAboutControlWasTriggered();
        break;
    default:
        break;
    }
}

void QtControlNavigation::onEvent(EventPtr e)
{
    NavigationControl::onEvent(e);

    if (e->accepted || !m_item || !enabled()) {
        return;
    }

    const bool next = e->type == Event::Down;
    const bool prev = e->type == Event::Up;
    const bool right = e->type == Event::Right;
    const bool left = e->type == Event::Left;

    switch (m_type) {
    case Type::ComboBox:
        if (next || prev) {
            changeValue(next);
            e->accepted = true;
        }
        break;
    case Type::SpinBox:
        if (next || prev) {
            changeValue(prev);
            e->accepted = true;
        }
        break;
    case Type::Slider:
        if (next || prev || right || left) {
            changeValue(prev || (m_item->property("mirrored").toBool() ? left : right));
            e->accepted = true;
        }
        break;
    default:
        break;
    }
}

void QtControlNavigation::changeValue(bool increase)
{
    if (m_type == Type::ComboBox) {
        QMetaObject::invokeMethod(m_item, increase ? "incrementCurrentIndex" : "decrementCurrentIndex");
        return;
    }

    //! NOTE The methods below don't emit the signals about changes made by the user,
    //! which extensions usually listen to, so we have to emit them ourselves.
    const QVariant oldValue = m_item->property("value");
    QMetaObject::invokeMethod(m_item, increase ? "increase" : "decrease");
    if (m_item->property("value") != oldValue) {
        QMetaObject::invokeMethod(m_item, m_type == Type::SpinBox ? "valueModified" : "moved");
    }
}
