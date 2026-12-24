/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include <QObject>
#include <QPointer>
#include <QQmlComponent>
#include <QQuickItem>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "iextensionsprovider.h"
#include "iextensionsuiengine.h"

#include "global/async/asyncable.h"

Q_MOC_INCLUDE("ui/qml/Muse/Ui/navigationsection.h")

namespace muse::ui {
class NavigationSection;
}

namespace muse::extensions {
class ExtensionNavigation;
class ExtensionBuilder : public QObject, public Contextable, public async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(QString title READ title NOTIFY titleChanged FINAL)
    Q_PROPERTY(QQuickItem * contentItem READ contentItem NOTIFY contentItemChanged FINAL)
    Q_PROPERTY(muse::ui::NavigationSection * navigationSection READ navigationSection WRITE setNavigationSection
               NOTIFY navigationSectionChanged FINAL)

    QML_ELEMENT

    ContextInject<IExtensionsProvider> provider = { this };
    ContextInject<IExtensionsUiEngine> engine = { this };

public:
    ExtensionBuilder(QObject* parent = nullptr);

    QString title() const;
    QQuickItem* contentItem() const;

    ui::NavigationSection* navigationSection() const;
    void setNavigationSection(ui::NavigationSection* section);

    Q_INVOKABLE void load(const QString& extension, const QString& action, QObject* itemParent);
    Q_INVOKABLE void unload();

signals:
    void titleChanged();
    void contentItemChanged();
    void navigationSectionChanged();

    void closeRequested();

private:

    void setTitle(QString title);
    void setupNavigation();

    QString validateImports(const io::path_t& qmlFilePath) const;

    QString m_title;
    QPointer<QQuickItem> m_contentItem;
    QPointer<ui::NavigationSection> m_navigationSection;
    ExtensionNavigation* m_navigation = nullptr;
};
}
