/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "popupview.h"

#include <algorithm>

#include "modularity/ioc.h"

#if defined(Q_OS_MAC)
#include "internal/platform/macos/macospopupviewclosecontroller.h"
#elif defined(Q_OS_WIN)
#include "internal/platform/win/winpopupviewclosecontroller.h"
#endif

using namespace muse::uicomponents;

static Qt::WindowFlags resolveWindowFlags()
{
    Qt::WindowFlags flags;
    if (qGuiApp->platformName().contains("wayland")) {
        flags = Qt::Popup;
    } else {
        flags = Qt::Tool;
    }

    static int sIsKde = -1;
    if (sIsKde == -1) {
        QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        QString session = qEnvironmentVariable("XDG_SESSION_DESKTOP").toLower();
        sIsKde = desktop.contains("kde") || session.contains("kde");
    }
    if (!sIsKde) {
        flags |= Qt::BypassWindowManagerHint;        // Otherwise, it does not work correctly on Gnome (Linux) when resizing)
    }

    flags |= Qt::FramelessWindowHint        // Without border
             | Qt::NoDropShadowWindowHint;   // Without system shadow

    return flags;
}

PopupView::PopupView(QQuickItem* parent)
    : WindowView(parent)
{
    setObjectName("PopupView");

    setShowArrow(true);
    setPadding(12);
}

PopupView::~PopupView()
{
    if (m_closeController) {
        delete m_closeController;
    }
}

void PopupView::initView()
{
    QQuickWindow::setDefaultAlphaBuffer(true);

    WindowView::initView();

    m_view->setFlags(resolveWindowFlags());
    m_view->setColor(Qt::transparent);

    m_shadowMouseFilter = new PopupShadowMouseFilter(this);
    m_view->installEventFilter(m_shadowMouseFilter);
}

void PopupView::initCloseController()
{
    muse::modularity::ContextPtr iocCtx = muse::iocCtxForQmlObject(this)();
#if defined(Q_OS_MAC)
    m_closeController = new MacOSPopupViewCloseController(iocCtx);
#elif defined(Q_OS_WIN)
    m_closeController = new WinPopupViewCloseController(iocCtx);
#else
    m_closeController = new PopupViewCloseController(iocCtx);
#endif

    m_closeController->init();

    m_closeController->setParentItem(parentItem());
    m_closeController->setWindow(window());
    m_closeController->setIsCloseOnPressOutsideParent(m_closePolicies & ClosePolicy::CloseOnPressOutsideParent);
    m_closeController->setCanClose(!m_closePolicies.testFlag(ClosePolicy::NoAutoClose));

    m_closeController->closeNotification().onNotify(this, [this]() {
        close();
    });
}

void PopupView::setParentItem(QQuickItem* parent)
{
    WindowView::setParentItem(parent);

    if (m_closeController) {
        m_closeController->setParentItem(parent);
    }
}

void PopupView::beforeOpen()
{
    WindowView::beforeOpen();

    if (!m_closeController) {
        initCloseController();
    }

    // The arrow is drawn where the shadow is, so with an arrow that area counts as part of the popup
    const int shadowWidth = m_showArrow ? 0 : m_padding;
    m_closeController->setShadowWidth(shadowWidth);
    m_shadowMouseFilter->setShadowWidth(shadowWidth);
    m_shadowMouseFilter->setParentItem(parentItem());

    m_closeController->setActive(true);

    qApp->installEventFilter(this);
}

void PopupView::onHidden()
{
    WindowView::onHidden();

    if (m_closeController) {
        m_closeController->setActive(false);
    }

    m_shadowMouseFilter->finish();

    qApp->removeEventFilter(this);
}

bool PopupView::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Move && watched == m_parentWindow) {
        repositionWindowIfNeed();
    }

    return WindowView::eventFilter(watched, event);
}

PopupView::ClosePolicies PopupView::closePolicies() const
{
    return m_closePolicies;
}

void PopupView::setClosePolicies(ClosePolicies closePolicies)
{
    if (m_closePolicies == closePolicies) {
        return;
    }

    m_closePolicies = closePolicies;

    if (m_closeController) {
        m_closeController->setIsCloseOnPressOutsideParent(closePolicies & ClosePolicy::CloseOnPressOutsideParent);
    }

    emit closePoliciesChanged(closePolicies);
}

QQuickItem* PopupView::anchorItem() const
{
    return m_anchorItem;
}

void PopupView::setAnchorItem(QQuickItem* anchorItem)
{
    if (m_anchorItem == anchorItem) {
        return;
    }

    m_anchorItem = anchorItem;
    emit anchorItemChanged(m_anchorItem);
}

QRectF PopupView::anchorGeometry() const
{
    QRectF geometry = currentScreenGeometry();
    if (m_anchorItem) {
        QPointF anchorItemTopLeft = m_anchorItem->mapToGlobal(QPoint(0, 0));
        geometry &= QRectF(anchorItemTopLeft, m_anchorItem->size());
    }

    return geometry;
}

PopupView::PlacementPolicies PopupView::placementPolicies() const
{
    return m_placementPolicies;
}

void PopupView::setPlacementPolicies(PlacementPolicies placementPolicies)
{
    if (m_placementPolicies == placementPolicies) {
        return;
    }

    m_placementPolicies = placementPolicies;
    emit placementPoliciesChanged(placementPolicies);
}

PopupPosition::Type PopupView::popupPosition() const
{
    return m_popupPosition;
}

void PopupView::setPopupPosition(PopupPosition::Type position)
{
    if (m_popupPosition == position) {
        return;
    }

    m_popupPosition = position;
    emit popupPositionChanged(m_popupPosition);
}

qreal PopupView::localX() const
{
    return m_localPos.x();
}

qreal PopupView::localY() const
{
    return m_localPos.y();
}

void PopupView::setLocalX(qreal x)
{
    if (qFuzzyCompare(m_localPos.x(), x)) {
        return;
    }

    m_localPos.setX(x);
    emit xChanged(m_localPos.x());

    repositionWindowIfNeed();
}

void PopupView::setLocalY(qreal y)
{
    if (qFuzzyCompare(m_localPos.y(), y)) {
        return;
    }

    m_localPos.setY(y);
    emit yChanged(m_localPos.y());

    repositionWindowIfNeed();
}

bool PopupView::showArrow() const
{
    return m_showArrow;
}

void PopupView::setShowArrow(bool showArrow)
{
    if (m_showArrow == showArrow) {
        return;
    }

    m_showArrow = showArrow;
    emit showArrowChanged(m_showArrow);
}

int PopupView::arrowX() const
{
    return m_arrowX;
}

int PopupView::arrowY() const
{
    return m_arrowY;
}

void PopupView::setArrowX(int arrowX)
{
    if (m_arrowX == arrowX) {
        return;
    }

    m_arrowX = arrowX;
    emit arrowXChanged(m_arrowX);
}

void PopupView::setArrowY(int arrowY)
{
    if (m_arrowY == arrowY) {
        return;
    }

    m_arrowY = arrowY;
    emit arrowYChanged(m_arrowY);
}

int PopupView::padding() const
{
    return m_padding;
}

void PopupView::setPadding(int padding)
{
    if (m_padding == padding) {
        return;
    }

    m_padding = padding;
    emit paddingChanged(m_padding);
}

int PopupView::distanceToParent() const
{
    return m_distanceToParent;
}

void PopupView::setDistanceToParent(int distance)
{
    if (m_distanceToParent == distance) {
        return;
    }

    m_distanceToParent = distance;
    emit distanceToParentChanged(m_distanceToParent);

    repositionWindowIfNeed();
}

void PopupView::close(bool force)
{
    if (m_closeController) {
        m_closeController->setCanClose(true);
    }
    WindowView::close(force);
}

void PopupView::repositionWindowIfNeed()
{
    if (!isOpened()) {
        return;
    }

    m_globalPos = QPointF();
    updateGeometry();
    m_view->setPosition(m_globalPos.toPoint());
    m_globalPos = QPoint();
}

void PopupView::updateGeometry()
{
    IF_ASSERT_FAILED(parentItem()) {
        return;
    }

    const QRectF contentRect = placeContent();
    m_globalPos = contentRect.topLeft() - QPointF(padding(), padding());

    updateArrowPosition();
}

QRect PopupView::viewGeometry() const
{
    const QSizeF shadowSize(padding() * 2, padding() * 2);
    return QRect(m_globalPos.toPoint(), (contentSize() + shadowSize).toSize());
}

QSizeF PopupView::contentSize() const
{
    return contentItem()->size() - QSizeF(padding() * 2, padding() * 2);
}

qreal PopupView::topLimit() const
{
    // macOS moves windows down that would lie behind the menu bar, so there the shadow has to fit too
    return currentScreenGeometry().top() + padding();
}

QRectF PopupView::availableGeometry() const
{
    QRectF geometry = anchorGeometry();
    geometry.setTop(std::max(geometry.top(), topLimit()));
    return geometry;
}

QRectF PopupView::placeContent()
{
    const QQuickItem* parent = parentItem();
    const QRectF parentRect(parent->mapToGlobal(QPointF(0, 0)), parent->size());
    const QRectF available = availableGeometry();

    // The arrow is drawn in the space between the parent and the content
    const qreal distance = showArrow() ? padding() : distanceToParent();

    QRectF content(parentRect.topLeft() + m_localPos, contentSize());
    if (showArrow()) {
        content.translate(padding(), padding());
    }

    const bool ignoreFit = m_placementPolicies.testFlag(PlacementPolicy::IgnoreFit);
    const bool canFitAbove = ignoreFit || parentRect.top() - distance - content.height() >= topLimit();
    const bool canFitBelow = ignoreFit || parentRect.bottom() + distance + content.height() <= available.bottom();
    const bool canFitLeft = ignoreFit || parentRect.left() - distance - content.width() >= currentScreenGeometry().left();
    const bool canFitRight = ignoreFit || parentRect.right() + distance + content.width() <= available.right();

    auto moveBelow = [&]() {
        content.moveTop(parentRect.bottom() + distance);
        setPopupPosition(PopupPosition::Bottom);
    };

    auto moveAbove = [&]() {
        content.moveBottom(parentRect.top() - distance);
        setPopupPosition(PopupPosition::Top);
    };

    auto moveLeft = [&]() {
        content.moveRight(parentRect.left() - distance);
        setPopupPosition(PopupPosition::Left);
    };

    auto moveRight = [&]() {
        content.moveLeft(parentRect.right() + distance);
        setPopupPosition(PopupPosition::Right);
    };

    bool placementDefault = m_placementPolicies.testFlag(PlacementPolicy::Default);
    bool preferBelow = m_placementPolicies.testFlag(PlacementPolicy::PreferBelow);
    bool preferAbove = m_placementPolicies.testFlag(PlacementPolicy::PreferAbove);
    bool preferLeft = m_placementPolicies.testFlag(PlacementPolicy::PreferLeft);
    bool preferRight = m_placementPolicies.testFlag(PlacementPolicy::PreferRight);

    if ((preferBelow || placementDefault) && canFitBelow) {
        moveBelow();
    } else if ((preferAbove || placementDefault) && canFitAbove) {
        moveAbove();
    } else if (preferLeft && canFitLeft) {
        moveLeft();
    } else if (preferRight && canFitRight) {
        moveRight();
    } else if (!canFitBelow && canFitAbove && (preferBelow || placementDefault)) {
        moveAbove();
    } else if (!canFitAbove && canFitBelow && (preferAbove || placementDefault)) {
        moveBelow();
    } else if (!canFitLeft && canFitRight && preferLeft) {
        moveRight();
    } else if (!canFitRight && canFitLeft && preferRight) {
        moveLeft();
    } else {
        // It fits nowhere, so put it to the right of the parent, as low as possible
        moveRight();
        content.moveBottom(available.bottom());
    }

    if (content.left() < available.left()) {
        content.moveLeft(available.left());
    }

    if (content.right() > available.right()) {
        content.moveRight(available.right());
    }

    return content;
}

void PopupView::updateArrowPosition()
{
    if (!showArrow()) {
        return;
    }

    const QQuickItem* parent = parentItem();
    QPointF parentTopLeft = parent->mapToGlobal(QPoint(0, 0));

    QRect viewGeometry = this->viewGeometry();
    QPointF viewTopLeft = QPointF(viewGeometry.x(), viewGeometry.y());
    QPointF viewTopRight = QPointF(viewGeometry.x() + viewGeometry.width(), viewGeometry.y());

    if (parentTopLeft.x() < viewTopLeft.x() || parentTopLeft.x() > viewTopRight.x()) {
        setArrowX(viewGeometry.width() / 2);
    } else {
        setArrowX(parentTopLeft.x() + (parent->width() / 2) - m_globalPos.x());
    }

    if (parentTopLeft.y() < viewTopLeft.y() || parentTopLeft.y() > viewGeometry.bottom()) {
        setArrowY(viewGeometry.height() / 2);
    } else {
        setArrowY(parentTopLeft.y() + (parent->height() / 2) - m_globalPos.y());
    }
}
