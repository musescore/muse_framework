/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include <QQuickItem>

#include "async/notification.h"
#include "async/asyncable.h"

#include "modularity/ioc.h"
#include "interactive/iinteractive.h"
#include "ui/imainwindow.h"

namespace muse::uicomponents {
class PopupViewCloseController : public QObject, public muse::Contextable, public async::Asyncable
{
    Q_OBJECT

    muse::ContextInject<IInteractive> interactive = { this };
    muse::ContextInject<ui::IMainWindow> mainWindow = { this };

public:
    explicit PopupViewCloseController(const muse::modularity::ContextPtr& iocCtx, QObject* parent = nullptr);
    ~PopupViewCloseController() override = default;

    void init();

    bool active() const;
    void setActive(bool active);

    QQuickItem* parentItem() const;
    void setParentItem(QQuickItem* parentItem);

    QWindow* popupWindow() const;
    void setWindow(QWindow* window);

    /// The width of the shadow around the popup's content, which does not count as part of the popup
    void setShadowWidth(int width);

    void setIsCloseOnPressOutsideParent(bool arg);
    void setCanClose(bool arg);

    async::Notification closeNotification() const;

private slots:
    void onApplicationStateChanged(Qt::ApplicationState state);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

    void doFocusOut(const QPointF& mousePos);
    void closeIfOutside(const QPointF& mousePos);
    virtual void doUpdateEventFilters();

    bool isMouseWithinBoundaries(const QPointF& mousePos) const;
    bool isMouseOnShadowOverParentWindow(const QPointF& mousePos) const;

    void notifyAboutClose();

private:
    QWindow* parentWindow() const;

    bool m_active = false;

    QQuickItem* m_parentItem = nullptr;
    QWindow* m_popupWindow = nullptr;
    int m_shadowWidth = 0;

    bool m_isCloseOnPressOutsideParent = false;
    bool m_canClose = true;

    async::Notification m_closeNotification;
};
}
