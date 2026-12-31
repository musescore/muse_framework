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

#include "dockbase.h"

#include <QRect>
#include <QTimer>

#include "log.h"

#include "kddockwidgets/src/core/DockRegistry.h"
#include "kddockwidgets/src/core/DockWidget.h"
#include "kddockwidgets/src/core/FloatingWindow.h"
#include "kddockwidgets/src/core/Group.h"
#include "kddockwidgets/src/core/Layout.h"
#include "kddockwidgets/src/core/MainWindow.h"
#include "kddockwidgets/src/core/View.h"
#include "kddockwidgets/src/qtquick/views/DockWidget.h"
#include "kddockwidgets/src/qtquick/views/Group.h"
#include "kddockwidgets/src/qtquick/views/View.h"
#include "kddockwidgets/src/qtquick/Action.h"

// This include pulls in kdbindings/signal.h which is incompatible with
// Qt's `emit` macro being defined. Temporarily undefine it, then restore it.
#ifdef emit
#undef emit
#include "kddockwidgets/src/core/layouting/Item_p.h"
#define emit
#else
#include "kddockwidgets/src/core/layouting/Item_p.h"
#endif

#include "idockwindow.h"
#include "qml/Muse/Dock/dockcentralview.h"
#include "qml/Muse/Dock/dockpageview.h"
#include "qml/Muse/Dock/dockpanelview.h"

#include "ui/qml/Muse/Ui/navigationsection.h"

#include "muse_framework_config.h"

namespace muse::dock {
static QSize adjustSizeByConstraints(const QSize& size, const QSize& min, const QSize& max)
{
    return size.expandedTo(min).boundedTo(max);
}

static KDDockWidgets::Location locationToKLocation(Location location)
{
    switch (location) {
    case Location::Left: return KDDockWidgets::Location_OnLeft;
    case Location::Right: return KDDockWidgets::Location_OnRight;
    case Location::Top: return KDDockWidgets::Location_OnTop;
    case Location::Bottom: return KDDockWidgets::Location_OnBottom;
    case Location::Center:
    case Location::Undefined:
        break;
    }

    return KDDockWidgets::Location_None;
}

static KDDockWidgets::Core::Group* groupForDockWidget(KDDockWidgets::Core::DockWidget* dw)
{
    if (!dw) {
        return nullptr;
    }
    auto* view = qobject_cast<KDDockWidgets::QtQuick::DockWidget*>(
        KDDockWidgets::QtQuick::asQQuickItem(dw));
    return view ? view->group() : nullptr;
}

static KDDockWidgets::QtQuick::Group* groupViewFor(KDDockWidgets::Core::Group* group)
{
    if (!group) {
        return nullptr;
    }
    return qobject_cast<KDDockWidgets::QtQuick::Group*>(
        KDDockWidgets::QtQuick::asQQuickItem(group));
}
}

using namespace muse::dock;

DockBase::DockBase(DockType type, QQuickItem* parent)
    : QQuickItem(parent), Contextable(muse::iocCtxForQmlObject(this))
{
    Q_ASSERT(type != DockType::Undefined);

    m_properties.type = type;
    m_properties.floatable = true;
    m_properties.closable = true;
    m_properties.resizable = true;
    m_properties.separatorsVisible = true;
}

QString DockBase::title() const
{
    return m_title;
}

int DockBase::minimumWidth() const
{
    return m_minimumWidth;
}

int DockBase::minimumHeight() const
{
    return m_minimumHeight;
}

int DockBase::maximumWidth() const
{
    return m_maximumWidth;
}

int DockBase::maximumHeight() const
{
    return m_maximumHeight;
}

int DockBase::contentWidth() const
{
    return m_contentWidth;
}

int DockBase::contentHeight() const
{
    return m_contentHeight;
}

QSize DockBase::preferredSize() const
{
    return QSize(width(), height());
}

int DockBase::locationProperty() const
{
    return static_cast<int>(m_properties.location);
}

Location DockBase::location() const
{
    return m_properties.location;
}

QPoint DockBase::globalPosition() const
{
    if (!m_dockWidget) {
        return QPoint();
    }

    KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
    if (!group) {
        return QPoint();
    }

    QQuickItem* groupView = KDDockWidgets::QtQuick::asQQuickItem(group);
    if (!groupView) {
        return QPoint();
    }

    return groupView->mapToGlobal(QPointF(0, 0)).toPoint();
}

QVariantList DockBase::dropDestinationsProperty() const
{
    return m_dropDestinations;
}

QList<DropDestination> DockBase::dropDestinations() const
{
    QList<DropDestination> result;

    for (const QVariant& obj : m_dropDestinations) {
        QVariantMap map = obj.toMap();

        DropDestination destination;
        destination.dock = map["dock"].value<DockBase*>();

        if (map.contains("dropLocation")) {
            destination.dropLocation = static_cast<Location>(map["dropLocation"].toInt());
        } else {
            destination.dropLocation = Location::Left;
        }

        if (map.contains("dropDistance")) {
            destination.dropDistance = map["dropDistance"].toInt();
        }

        result << destination;
    }

    return result;
}

bool DockBase::closable() const
{
    return m_properties.closable;
}

bool DockBase::resizable() const
{
    return m_properties.resizable;
}

bool DockBase::separatorsVisible() const
{
    return m_properties.separatorsVisible;
}

bool DockBase::defaultVisibility() const
{
    return m_defaultVisibility;
}

bool DockBase::isCompact() const
{
    return m_isCompact;
}

int DockBase::compactPriorityOrder() const
{
    return m_compactPriorityOrder;
}

int DockBase::nonCompactWidth() const
{
    return m_nonCompactWidth;
}

bool DockBase::floatable() const
{
    return m_properties.floatable;
}

bool DockBase::floating() const
{
    return m_floating;
}

bool DockBase::inited() const
{
    return m_inited;
}

DockType DockBase::type() const
{
    return m_properties.type;
}

KDDockWidgets::Core::DockWidget* DockBase::dockWidget() const
{
    return m_dockWidget;
}

void DockBase::setTitle(const QString& title)
{
    if (title == m_title) {
        return;
    }

    m_title = title;
    emit titleChanged();
}

void DockBase::setMinimumWidth(int width)
{
    if (width == minimumWidth()) {
        return;
    }

    m_minimumWidth = width;
    emit minimumSizeChanged();
}

void DockBase::setMinimumHeight(int height)
{
    if (height == minimumHeight()) {
        return;
    }

    m_minimumHeight = height;
    emit minimumSizeChanged();
}

void DockBase::setMaximumWidth(int width)
{
    if (width == maximumWidth()) {
        return;
    }

    m_maximumWidth = width;
    emit maximumSizeChanged();
}

void DockBase::setMaximumHeight(int height)
{
    if (height == maximumHeight()) {
        return;
    }

    m_maximumHeight = height;
    emit maximumSizeChanged();
}

void DockBase::setContentWidth(int width)
{
    if (m_contentWidth == width) {
        return;
    }

    m_contentWidth = width;
    emit contentSizeChanged();
}

void DockBase::setContentHeight(int height)
{
    if (m_contentHeight == height) {
        return;
    }

    m_contentHeight = height;
    emit contentSizeChanged();
}

void DockBase::setLocation(int location)
{
    if (location == m_properties.location) {
        return;
    }

    m_properties.location = static_cast<Location>(location);
    emit locationChanged();
}

void DockBase::setDropDestinations(const QVariantList& destinations)
{
    if (m_dropDestinations == destinations) {
        return;
    }

    m_dropDestinations = destinations;
    emit dropDestinationsChanged();
}

void DockBase::setFloatable(bool floatable)
{
    if (floatable == m_properties.floatable) {
        return;
    }

    m_properties.floatable = floatable;
    emit floatableChanged();
}

void DockBase::setClosable(bool closable)
{
    if (closable == m_properties.closable) {
        return;
    }

    m_properties.closable = closable;
    emit closableChanged();
}

void DockBase::setResizable(bool resizable)
{
    if (resizable == m_properties.resizable) {
        return;
    }

    m_properties.resizable = resizable;
    emit resizableChanged();
}

void DockBase::setSeparatorsVisible(bool visible)
{
    if (visible == m_properties.separatorsVisible) {
        return;
    }

    m_properties.separatorsVisible = visible;
    emit separatorsVisibleChanged();
}

void DockBase::setIsCompact(bool compact)
{
    if (m_isCompact == compact) {
        return;
    }

    if (compact) {
        m_nonCompactWidth = width();
    }

    m_isCompact = compact;
    emit isCompactChanged();
}

void DockBase::setCompactPriorityOrder(int order)
{
    if (m_compactPriorityOrder == order) {
        return;
    }

    m_compactPriorityOrder = order;
    emit compactPriorityOrderChanged();
}

void DockBase::setFloating(bool floating)
{
    IF_ASSERT_FAILED(m_dockWidget) {
        return;
    }

    if (!floating && !m_dockWidget->isFloating() && m_dockWidget->floatingWindow()) {
        //! NOTE: KDDW's DockWidget::setFloating(false) is a no-op when multiple tabs share
        //!       the floating window because isFloating() requires hasSingleDockWidget().
        //!       Re-dock directly into the main window (tabbing onto a docked match if any).
        DockPageView* page = nullptr;
        if (const auto provider = dockWindowProvider()) {
            if (IDockWindow* window = provider->window()) {
                page = window->currentPage();
            }
        }

        if (page) {
            if (auto* thisPanel = dynamic_cast<DockPanelView*>(this)) {
                if (DockPanelView* destinationPanel = page->findPanelForTab(thisPanel)) {
                    destinationPanel->addPanelAsTab(thisPanel);
                    updateFloatingStatus();
                    return;
                }
            }
        }

        const auto mainWindows = KDDockWidgets::DockRegistry::self(iocContext()->id)->mainwindows();
        if (!mainWindows.isEmpty()) {
            const Location loc = location();
            const KDDockWidgets::Location kLoc = locationToKLocation(loc);
            KDDockWidgets::Core::DockWidget* relativeTo = nullptr;
            if (page && page->centralDock() && (loc == Location::Left || loc == Location::Right)) {
                relativeTo = page->centralDock()->dockWidget();
            }

            if (kLoc != KDDockWidgets::Location_None) {
                mainWindows.first()->addDockWidget(
                    m_dockWidget,
                    kLoc,
                    relativeTo,
                    KDDockWidgets::InitialOption(KDDockWidgets::InitialVisibilityOption::StartVisible, preferredSize()));
                updateFloatingStatus();
                return;
            }
        }
    }

    m_dockWidget->setFloating(floating);
}

void DockBase::setNavigationSection(ui::NavigationSection* section)
{
    if (m_navigationSection == section) {
        return;
    }

    m_navigationSection = section;
    emit navigationSectionChanged();
}

void DockBase::setContentNavigationPanelOrderStart(int order)
{
    if (m_contentNavigationPanelOrderStart == order) {
        return;
    }

    m_contentNavigationPanelOrderStart = order;
    emit contentNavigationPanelOrderStartChanged();
}

void DockBase::init()
{
    IF_ASSERT_FAILED(m_dockWidget) {
        return;
    }

    setVisible(m_dockWidget->isOpen());
    setInited(true);

    applySizeConstraints();
    updateFloatingStatus();
    syncFloatingLayoutSize();
}

void DockBase::syncFloatingLayoutSize()
{
    if (!m_dockWidget) {
        return;
    }

    //! NOTE: The layout doesn't follow the window resizes while the layout is being restored,
    //!       so the docks of a restored floating window keep the size from the saved layout
    //!       and the content is clipped until the user resizes the window.
    //!       So sync the layout size with the window
    KDDockWidgets::Core::FloatingWindow* window = m_dockWidget->floatingWindow();
    KDDockWidgets::Core::Layout* layout = window ? window->layout() : nullptr;
    KDDockWidgets::Core::View* layoutView = layout ? layout->view() : nullptr;
    if (layoutView) {
        layout->setLayoutSize(layoutView->size());
    }
}

void DockBase::deinit()
{
    setInited(false);
}

bool DockBase::isOpen() const
{
    IF_ASSERT_FAILED(m_dockWidget) {
        return false;
    }

    return m_dockWidget->isOpen();
}

void DockBase::open()
{
    TRACEFUNC;

    IF_ASSERT_FAILED(m_dockWidget) {
        return;
    }

    setVisible(true);
    m_dockWidget->open();

    applySizeConstraints();
}

void DockBase::close()
{
    TRACEFUNC;

    IF_ASSERT_FAILED(m_dockWidget) {
        return;
    }

    m_dockWidget->close();
    setVisible(false);
}

void DockBase::showHighlighting(const QRect& highlightingRect)
{
    if (highlightingRect == m_properties.highlightingRect) {
        return;
    }

    m_properties.highlightingRect = highlightingRect;
    writeProperties();
}

void DockBase::hideHighlighting()
{
    showHighlighting(QRect());
}

QRect DockBase::frameGeometry() const
{
    if (m_dockWidget && m_dockWidget->isVisible()) {
        return m_dockWidget->groupGeometry();
    }

    return QRect();
}

bool DockBase::isInSameFrame(const DockBase* other) const
{
    IF_ASSERT_FAILED(other) {
        return false;
    }

    KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
    KDDockWidgets::Core::Group* otherGroup = groupForDockWidget(other->dockWidget());

    if (!group || !otherGroup) {
        return false;
    }

    return group == otherGroup;
}

void DockBase::setFramePanelOrder(int order)
{
    if (!m_dockWidget) {
        return;
    }

    KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
    if (!group) {
        return;
    }

    if (group->beingDeletedLater()) {
        return;
    }

    KDDockWidgets::QtQuick::Group* groupView = groupViewFor(group);
    if (!groupView) {
        return;
    }

    QQuickItem* frameVisualItem = groupView->visualItem();
    if (!frameVisualItem) {
        return;
    }

    frameVisualItem->setProperty("titleBarNavigationPanelOrder", order);
}

void DockBase::resetToDefault()
{
    setVisible(m_defaultVisibility);
}

void DockBase::resize(int width, int height)
{
    TRACEFUNC;

    if (!m_dockWidget) {
        return;
    }

    width = std::max(width, m_minimumWidth);
    height = std::max(height, m_minimumHeight);

    if (m_maximumWidth > 0) {
        width = std::min(width, std::max(m_maximumWidth, m_minimumWidth));
    }

    if (m_maximumHeight > 0) {
        height = std::min(height, std::max(m_maximumHeight, m_minimumHeight));
    }

    //! NOTE: Use the actual size in the layout, the item size may be overridden from QML
    const int deltaWidth = width - m_dockWidget->width();
    const int deltaHeight = height - m_dockWidget->height();
    if (deltaWidth == 0 && deltaHeight == 0) {
        return;
    }

    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    switch (location()) {
    case Location::Bottom: top = deltaHeight;
        break;
    case Location::Top: bottom = deltaHeight;
        break;
    case Location::Left: right = deltaWidth;
        break;
    case Location::Right: left = deltaWidth;
        break;
    case Location::Center:
    case Location::Undefined: break;
    }

    m_dockWidget->resizeInLayout(left, top, right, bottom);
}

muse::ui::INavigationSection* DockBase::navigationSection() const
{
    return m_navigationSection;
}

muse::ui::NavigationSection* DockBase::navigationSection_property() const
{
    return m_navigationSection;
}

int DockBase::contentNavigationPanelOrderStart() const
{
    return m_contentNavigationPanelOrderStart;
}

void DockBase::componentComplete()
{
    TRACEFUNC;

    QQuickItem::componentComplete();

    auto children = childItems();
    IF_ASSERT_FAILED_X(children.size() == 1, "Dock must have only one child as its content!") {
        return;
    }

    QQuickItem* content = children.first();
    IF_ASSERT_FAILED(content) {
        return;
    }

    const QString name = objectName();

    if (content->objectName().isEmpty()) {
        content->setObjectName(name + "_content");
    }

    auto* dockWidgetView = new KDDockWidgets::QtQuick::DockWidget(iocContext()->id, name);
    dockWidgetView->setObjectName(name);
    m_dockWidget = dockWidgetView->dockWidget();
    dockWidgetView->setGuestItem(content);
    m_dockWidget->setTitle(m_title);

    writeProperties();
    setUpFrameConnections();

    QQuickItem* dockWidgetItem = KDDockWidgets::QtQuick::asQQuickItem(m_dockWidget);
    connect(dockWidgetItem, &QQuickItem::widthChanged, this, [this]() {
        if (m_dockWidget) {
            setWidth(m_dockWidget->width());
            if (inited()) {
                applySizeConstraints();
            }
        }
    });

    connect(dockWidgetItem, &QQuickItem::heightChanged, this, [this]() {
        if (m_dockWidget) {
            setHeight(m_dockWidget->height());
            if (inited()) {
                applySizeConstraints();
            }
        }
    });

    connect(this, &DockBase::minimumSizeChanged, this, &DockBase::applySizeConstraints);
    connect(this, &DockBase::maximumSizeChanged, this, &DockBase::applySizeConstraints);
    connect(this, &DockBase::frameCurrentWidgetChanged, this, [this]() {
        KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
        if (inited() && group && group->currentDockWidget() == m_dockWidget) {
            applySizeConstraints();
        }
    });

    m_defaultVisibility = isVisible();
}

void DockBase::applySizeConstraints()
{
    if (!m_dockWidget) {
        return;
    }

    TRACEFUNC;

    KDDockWidgets::Core::View* dockWidgetView = m_dockWidget->view();

    int minWidth = m_minimumWidth > 0 ? m_minimumWidth : dockWidgetView->minSize().width();
    int minHeight = m_minimumHeight > 0 ? m_minimumHeight : dockWidgetView->minSize().height();
    int maxWidth = m_maximumWidth > 0 ? m_maximumWidth : dockWidgetView->maxSizeHint().width();
    int maxHeight = m_maximumHeight > 0 ? m_maximumHeight : dockWidgetView->maxSizeHint().height();

    minWidth = std::min(minWidth, maxWidth);
    minHeight = std::min(minHeight, maxHeight);
    maxWidth = std::max(maxWidth, minWidth);
    maxHeight = std::max(maxHeight, minHeight);

    QSize minimumSize(minWidth, minHeight);
    QSize maximumSize(maxWidth, maxHeight);

    if (!m_properties.resizable) {
        maximumSize = minimumSize;
    }

    KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);

    //! NOTE: Skip applying floating size constraints while the dock's group is still in the main
    //!       layout - fixes the top row growing taller on undock.
    if (m_floating && group && group->isInMainWindow()) {
        return;
    }

    const bool isActiveInGroup = !group || !group->currentDockWidget() || group->currentDockWidget() == m_dockWidget;

    if (group && isActiveInGroup) {
        group->view()->setMinimumSize(minimumSize);
        group->view()->setMaximumSize(maximumSize);
    }

    dockWidgetView->setMinimumSize(minimumSize);
    dockWidgetView->setMaximumSize(maximumSize);

    if (isActiveInGroup) {
        if (KDDockWidgets::Core::FloatingWindow* window = m_dockWidget->floatingWindow()) {
            //! NOTE: The floating window draws shadow around the dock content (see DockFloatingWindow.qml),
            //! so the window must be larger than the content by that shadow on each side.
            const int shadow = 2 * (DOCK_WINDOW_SHADOW + 1 /*border*/);
            const QSize windowMinimumSize = minimumSize + QSize(shadow, shadow);
            const QSize windowMaximumSize = maximumSize + QSize(shadow, shadow);

            window->view()->setMinimumSize(windowMinimumSize);
            window->view()->setMaximumSize(windowMaximumSize);

            const QRect currentWinGeometry = window->view()->geometry();
            const QSize winSize = adjustSizeByConstraints(currentWinGeometry.size(), windowMinimumSize, windowMaximumSize);
            if (winSize != currentWinGeometry.size()) {
                window->view()->setGeometry(QRect(currentWinGeometry.topLeft(), winSize));
            }
        }
    }

    //! NOTE: The group derives its minimum size from its dock widgets, so the layout
    //! picks up the old minimum when the group constraints are applied
    syncLayoutItemMinSize();

    //! NOTE: The layout doesn't shrink the item when the maximum size decreases
    fitSizeIntoMaximum();
}

void DockBase::fitSizeIntoMaximum()
{
    if (!m_dockWidget || !m_inited) {
        return;
    }

    KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
    if (!group || !group->isInMainWindow()) {
        return;
    }

    //! NOTE: The layout treats the maximum size only as a hint and doesn't shrink the item
    //! when it decreases, so shrink it explicitly. The side at the edge of the layout
    //! isn't changed, so shrink the opposite side if the excess remains
    auto excessWidth = [this]() {
        return m_maximumWidth > 0 ? m_dockWidget->width() - std::max(m_maximumWidth, m_minimumWidth) : 0;
    };

    auto excessHeight = [this]() {
        return m_maximumHeight > 0 ? m_dockWidget->height() - std::max(m_maximumHeight, m_minimumHeight) : 0;
    };

    //! NOTE: Left side
    if (excessWidth() > 0) {
        m_dockWidget->resizeInLayout(-excessWidth(), 0, 0, 0);
    }

    //! NOTE: Right side
    if (excessWidth() > 0) {
        m_dockWidget->resizeInLayout(0, 0, -excessWidth(), 0);
    }

    //! NOTE: Top side
    if (excessHeight() > 0) {
        m_dockWidget->resizeInLayout(0, -excessHeight(), 0, 0);
    }

    //! NOTE: Bottom side
    if (excessHeight() > 0) {
        m_dockWidget->resizeInLayout(0, 0, 0, -excessHeight());
    }
}

void DockBase::syncLayoutItemMinSize()
{
    if (!m_dockWidget) {
        return;
    }

    KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
    if (!group) {
        return;
    }

    KDDockWidgets::Core::Item* item = group->layoutItem();
    if (!item) {
        return;
    }

    //! NOTE: The layouting item caches the guest minimum; force it to match the group's current
    //! minimum so the container's minimum size reflects
    const QSize min = group->view()->minSize();
    if (item->minSize() != min) {
        item->setMinSize(min);
    }
}

void DockBase::setUpFrameConnections()
{
    IF_ASSERT_FAILED(m_dockWidget) {
        return;
    }

    QQuickItem* dockWidgetItem = KDDockWidgets::QtQuick::asQQuickItem(m_dockWidget);
    IF_ASSERT_FAILED(dockWidgetItem) {
        return;
    }

    auto floatingChangedConnection = std::make_shared<QMetaObject::Connection>();
    auto widgetChangedConnection = std::make_shared<QMetaObject::Connection>();

    connect(dockWidgetItem, &QQuickItem::parentChanged, this,
            [this, floatingChangedConnection, widgetChangedConnection]()
    {
        if (floatingChangedConnection) {
            disconnect(*floatingChangedConnection);
            doSetFloating(false);
        }

        if (widgetChangedConnection) {
            disconnect(*widgetChangedConnection);
        }

        QQuickItem* dockWidgetItem = KDDockWidgets::QtQuick::asQQuickItem(m_dockWidget);
        if (!m_dockWidget || !dockWidgetItem || !dockWidgetItem->parentItem()) {
            return;
        }

        KDDockWidgets::Core::Group* group = groupForDockWidget(m_dockWidget);
        if (!group) {
            return;
        }

        //! NOTE: window will be available later
        //! So it is important to apply size constraints
        //! and emit floatingChanged() after that
        QTimer::singleShot(0, this, [this]() {
            updateFloatingStatus();

            if (m_floating) {
                applySizeConstraints();
            }
        });

        KDDockWidgets::QtQuick::Group* groupView = groupViewFor(group);
        if (groupView) {
            *floatingChangedConnection = connect(groupView, &QQuickItem::parentChanged,
                                                 this, &DockBase::onIsInMainWindowChanged,
                                                 Qt::UniqueConnection);
            *widgetChangedConnection = connect(groupView, &KDDockWidgets::QtQuick::Group::currentDockWidgetChanged,
                                               this, &DockBase::frameCurrentWidgetChanged,
                                               Qt::UniqueConnection);
        }
    });

    auto* action = static_cast<KDDockWidgets::QtQuick::Action*>(m_dockWidget->toggleAction());
    connect(action, &KDDockWidgets::QtQuick::Action::toggled, this, [this]() {
        if (!isOpen()) {
            doSetFloating(false);
        }
    });
}

void DockBase::updateFloatingStatus()
{
    bool floating = m_dockWidget && m_dockWidget->floatingWindow();

    doSetFloating(floating);
}

void DockBase::onIsInMainWindowChanged()
{
    updateFloatingStatus();
    applySizeConstraints();
}

void DockBase::doSetFloating(bool floating)
{
    if (m_floating == floating) {
        return;
    }

    m_floating = floating;
    emit floatingChanged();
}

void DockBase::writeProperties()
{
    if (m_dockWidget) {
        writePropertiesToObject(m_properties, *m_dockWidget);
    }
}

void DockBase::setInited(bool inited)
{
    if (m_inited == inited) {
        return;
    }

    m_inited = inited;
    emit initedChanged();
}

bool DropDestination::operator==(const DropDestination& dest) const
{
    return dock == dest.dock && dropLocation == dest.dropLocation && dropDistance == dest.dropDistance;
}

bool DropDestination::isValid() const
{
    return dock != nullptr;
}

void DropDestination::clear()
{
    dock = nullptr;
    dropLocation = Location::Undefined;
    dropDistance = 0;
}
