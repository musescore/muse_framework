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

#include "menuview.h"

#include "log.h"

using namespace muse::uicomponents;

static const QString MENU_VIEW_CONTENT_OBJECT_NAME("_MenuViewContent");

// Padding so that our menus don't "collide" with the top/bottom of our screen...
static const int TOP_BOTTOM_EDGE_PADDING = 16;

MenuView::MenuView(QQuickItem* parent)
    : PopupView(parent)
{
    setObjectName("MenuView");

    setShowArrow(false);
    setPadding(8);
}

bool MenuView::isSearchable() const
{
    return m_isSearchable;
}

void MenuView::setIsSearchable(bool isSearchable)
{
    if (m_isSearchable == isSearchable) {
        return;
    }
    m_isSearchable = isSearchable;
    emit isSearchableChanged();
}

bool MenuView::isSearching() const
{
    return m_isSearching;
}

void MenuView::setIsSearching(bool isSearching)
{
    IF_ASSERT_FAILED(m_isSearchable || !isSearching) {
        return;
    }
    if (m_isSearching == isSearching) {
        return;
    }
    m_isSearching = isSearching;
    emit isSearchingChanged();
}

int MenuView::viewMargins() const
{
    return 4;
}

Qt::AlignmentFlag MenuView::cascadeAlign() const
{
    return m_cascadeAlign;
}

void MenuView::setCascadeAlign(Qt::AlignmentFlag cascadeAlign)
{
    if (m_cascadeAlign == cascadeAlign) {
        return;
    }

    m_cascadeAlign = cascadeAlign;
    emit cascadeAlignChanged(m_cascadeAlign);
}

void MenuView::componentComplete()
{
    m_contentItem->setObjectName(m_contentItem->objectName() + MENU_VIEW_CONTENT_OBJECT_NAME);

    PopupView::componentComplete();
}

QRectF MenuView::placeContent()
{
    // Desired height & width come from QML - these represent the hypothetical size of the
    // menu if there were no restrictions from the screen...
    setContentHeight(m_desiredHeight);
    setContentWidth(m_desiredWidth);

    const QQuickItem* parent = parentItem();
    const QRectF parentRect(parent->mapToGlobal(QPointF(0, 0)), parent->size());
    const QRectF available = anchorGeometry().adjusted(0, TOP_BOTTOM_EDGE_PADDING, 0, -TOP_BOTTOM_EDGE_PADDING);

    QRectF content(parentRect.topLeft() + m_localPos, contentSize());

    PopupPosition::Type newPopupPos = popupPosition();
    setCascadeAlign(Qt::AlignmentFlag::AlignRight);

    const auto shrinkBy = [&](qreal overlap) {
        setContentHeight(m_desiredHeight - overlap);
        content.setHeight(contentHeight());
    };

    // Shrink and move the popup down if we detect an overlap with the top of the available area...
    const auto clampTopIfNeed = [&]() {
        const qreal topOverlap = available.top() - content.top();
        if (topOverlap > 0) {
            shrinkBy(topOverlap);
            content.moveTop(available.top());
        }
    };

    const QQuickItem* parentMenuContentItem = this->parentMenuContentItem();
    const bool isCascade = parentMenuContentItem != nullptr;

    if (isCascade) {
        // Position submenus to the right of the parent, at the same height...
        content.moveTopLeft(QPointF(parentRect.right(), parentRect.top() - viewMargins()));
    }

    if (content.left() < available.left()) {
        content.moveLeft(available.left());
    }

    const bool isSearchingAbove = isSearching() && popupPosition() == PopupPosition::Top;
    const bool isSearchingRight = isSearching() && popupPosition() == PopupPosition::Right;
    const bool isSearchingBottom = isSearching() && popupPosition() == PopupPosition::Bottom;

    const auto doRepositionResize = [&]() { // This gets quite complicated - lambda avoids nesting...
        // See usage of this lambda - it should only be called if we're searching or if we've detected
        // an overlap with the bottom of the available area...

        const qreal bottomOverlap = content.bottom() - available.bottom();

        if (isCascade) {
            // Submenu overlaps bottom - move up by overlap amount (don't change X)...
            content.moveBottom(available.bottom());
            clampTopIfNeed();
            return;
        }

        if (isSearchingBottom) {
            if (bottomOverlap > 0) {
                // Resize the popup so that it doesn't extend beyond the bottom of the screen...
                shrinkBy(bottomOverlap);
            }
            return; // We're searching, so don't reposition the popup...
        }

        const qreal topOverlap = available.top() - (parentRect.top() - content.height());
        if (isSearchingAbove && topOverlap > 0) {
            shrinkBy(topOverlap);
            // No early return - we still need to actively position above...
        }

        // Searching right is an intermediate state that should never actually happen. When the popup is initially
        // positioned to the right and we start a search, we immediately reposition above...
        if (isSearchingAbove || isSearchingRight || topOverlap < 0) {
            // Place above...
            content.moveBottom(parentRect.top());
            newPopupPos = PopupPosition::Top;
            return;
        }

        if (!isSearching()) {
            // Place to the right...
            content.moveLeft(parentRect.right());
            content.moveBottom(available.bottom());
            clampTopIfNeed();
            newPopupPos = PopupPosition::Right;
        }
    };

    // When searching a menu - we need to actively preserve the position / resize...
    const bool overlapsBottom = content.bottom() > available.bottom();
    if (isSearching() || overlapsBottom) {
        doRepositionResize();
    }

    const Qt::AlignmentFlag parentCascadeAlign = this->parentCascadeAlign(parentMenuContentItem);
    if (content.right() > available.right() || parentCascadeAlign != Qt::AlignmentFlag::AlignRight) {
        if (isCascade) {
            // move to the left of the parent
            content.moveRight(parentRect.left());
            setCascadeAlign(Qt::AlignmentFlag::AlignLeft);
            newPopupPos = PopupPosition::Right;
        } else {
            content.moveRight(available.right());
        }
    }

    setPopupPosition(newPopupPos);

    return content;
}

QSizeF MenuView::contentSize() const
{
    return QSizeF(contentWidth(), contentHeight());
}

Qt::AlignmentFlag MenuView::parentCascadeAlign(const QQuickItem* parent) const
{
    if (!parent) {
        return Qt::AlignmentFlag::AlignRight;
    }

    return static_cast<Qt::AlignmentFlag>(parent->property("cascadeAlign").toInt());
}

QQuickItem* MenuView::parentMenuContentItem() const
{
    QQuickItem* parent = parentItem();
    while (parent) {
        if (parent->objectName().contains(MENU_VIEW_CONTENT_OBJECT_NAME)) {
            return parent;
        }

        parent = parent->parentItem();
    }

    return nullptr;
}

int MenuView::contentWidth() const
{
    return m_contentWidth;
}

void MenuView::setContentWidth(int newContentWidth)
{
    if (m_contentWidth == newContentWidth) {
        return;
    }

    m_contentWidth = newContentWidth;
    emit contentWidthChanged();
}

int MenuView::contentHeight() const
{
    return m_contentHeight;
}

void MenuView::setContentHeight(int newContentHeight)
{
    if (m_contentHeight == newContentHeight) {
        return;
    }

    m_contentHeight = newContentHeight;
    emit contentHeightChanged();
}

int MenuView::desiredHeight() const
{
    return m_desiredHeight;
}

void MenuView::setDesiredHeight(int desiredHeight)
{
    if (m_desiredHeight == desiredHeight) {
        return;
    }

    m_desiredHeight = desiredHeight;
    emit desiredHeightChanged();

    QMetaObject::invokeMethod(this, [this] {
        repositionWindowIfNeed();
    }, Qt::QueuedConnection);
}

int MenuView::desiredWidth() const
{
    return m_desiredWidth;
}

void MenuView::setDesiredWidth(int desiredWidth)
{
    if (m_desiredWidth == desiredWidth) {
        return;
    }

    m_desiredWidth = desiredWidth;
    emit desiredWidthChanged();

    QMetaObject::invokeMethod(this, [this] {
        repositionWindowIfNeed();
    }, Qt::QueuedConnection);
}
