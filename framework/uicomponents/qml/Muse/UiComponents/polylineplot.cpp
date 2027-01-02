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

#include "polylineplot.h"

#include <QCursor>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QHoverEvent>
#include <QMouseEvent>

#include <algorithm>
#include <cmath>

#include "realfn.h"

using namespace muse::uicomponents;

namespace {
constexpr double MOVE_THRESHOLD = 3.0;
constexpr double EPSILON = 1e-12;
constexpr double BOUNDARY_MARGIN = 0.1;

static constexpr int INVALID_POINT_IDX = -1;
static constexpr int PENDING_POINT_IDX = -2;

static inline qreal toPxX(const QQuickItem* item, qreal xN)
{
    return xN * item->width();
}

static inline qreal toPxY(const QQuickItem* item, qreal yN)
{
    const qreal h = item->height();
    if (h <= 0.0) {
        return 0.0;
    }

    // NOTE: preserve full height of the line at top/bottom edges
    const auto* polyline = static_cast<const PolylinePlot*>(item);
    const qreal inset = std::clamp(polyline->lineWidth() * 0.5, 0.0, h * 0.5);
    const qreal drawableHeight = h - (2.0 * inset);

    return inset + (1.0 - yN) * drawableHeight;
}

static qreal pointToSegmentDistance(const QPointF& point, const QPointF& segmentStart, const QPointF& segmentEnd)
{
    const QPointF segment = segmentEnd - segmentStart;
    const qreal segmentLengthSquared = QPointF::dotProduct(segment, segment);
    if (segmentLengthSquared <= EPSILON) {
        return std::hypot(point.x() - segmentStart.x(), point.y() - segmentStart.y());
    }

    const QPointF segmentStartToPoint = point - segmentStart;
    qreal t = QPointF::dotProduct(segmentStartToPoint, segment) / segmentLengthSquared;
    t = std::max<qreal>(0.0, std::min<qreal>(1.0, t));

    const QPointF closestPoint = segmentStart + segment * t;
    return std::hypot(point.x() - closestPoint.x(), point.y() - closestPoint.y());
}

static GhostPoint ghostPointToSegmentDistance(const QPointF& point, const QPointF& segmentStart, const QPointF& segmentEnd)
{
    const QPointF segment = segmentEnd - segmentStart;
    const qreal segmentLengthSquared = QPointF::dotProduct(segment, segment);
    if (segmentLengthSquared <= EPSILON) {
        const qreal distance = std::hypot(point.x() - segmentStart.x(), point.y() - segmentStart.y());
        return { segmentStart, distance };
    }

    const QPointF segmentStartToPoint = point - segmentStart;
    qreal t = QPointF::dotProduct(segmentStartToPoint, segment) / segmentLengthSquared;
    t = std::max<qreal>(0.0, std::min<qreal>(1.0, t));

    const QPointF closestPoint = segmentStart + segment * t;
    const qreal distance = std::hypot(point.x() - closestPoint.x(), point.y() - closestPoint.y());
    return { closestPoint, distance };
}

// NOTE: can be replaced with std::lerp in C++20
static double lerp(double a, double b, double t)
{
    return a + (b - a) * t;
}

// compute Y at X using linear interpolation
static double valueAtX(const QVector<QPointF>& sortedPoints, double x)
{
    if (sortedPoints.isEmpty()) {
        return 0.0;
    }

    if (x <= sortedPoints.front().x()) {
        return sortedPoints.front().y();
    }

    if (x >= sortedPoints.back().x()) {
        return sortedPoints.back().y();
    }

    for (int i = 0; i < sortedPoints.size() - 1; ++i) {
        const auto& a = sortedPoints[i];
        const auto& b = sortedPoints[i + 1];
        if (x >= a.x() && x <= b.x()) {
            const double dx = b.x() - a.x();
            if (std::abs(dx) <= EPSILON) {
                return a.y();
            }
            const double t = (x - a.x()) / dx;
            return lerp(a.y(), b.y(), t);
        }
    }

    return sortedPoints.back().y();
}
}

PolylinePlot::PolylinePlot(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);

    setAntialiasing(true);
    setOpaquePainting(false);

    m_standardPointStyle = new PolylinePointStyle(this);
    QObject::connect(m_standardPointStyle, &PolylinePointStyle::styleChanged, this, [this]() {
        update();
    });

    m_ghostPointStyle = new PolylinePointStyle(this);
    QObject::connect(m_ghostPointStyle, &PolylinePointStyle::styleChanged, this, [this]() {
        update();
    });

    m_selectedPointStyle = new PolylinePointStyle(this);
    QObject::connect(m_selectedPointStyle, &PolylinePointStyle::styleChanged, this, [this]() {
        update();
    });
}

void PolylinePlot::cancelEdit()
{
    m_hoveredOnLine = false;
    resetGestureState();
}

PolylinePointStyle* PolylinePlot::standardPointStyle()
{
    return m_standardPointStyle;
}

PolylinePointStyle* PolylinePlot::ghostPointStyle()
{
    return m_ghostPointStyle;
}

PolylinePointStyle* PolylinePlot::selectedPointStyle()
{
    return m_selectedPointStyle;
}

bool PolylinePlot::ghostPointsEnabled() const
{
    return m_ghostPointsEnabled;
}

void PolylinePlot::setGhostPointsEnabled(bool v)
{
    if (m_ghostPointsEnabled == v) {
        return;
    }

    m_ghostPointsEnabled = v;
    emit ghostPointsEnabledChanged();

    update();
}

bool PolylinePlot::selectedPointsEnabled() const
{
    return m_selectedPointsEnabled;
}

void PolylinePlot::setSelectedPointsEnabled(bool v)
{
    if (m_selectedPointsEnabled == v) {
        return;
    }

    m_selectedPointsEnabled = v;
    emit selectedPointsEnabledChanged();

    update();
}

bool PolylinePlot::hasSelectedPoints() const
{
    return m_selectedPointsEnabled && !m_selectedPointsIndices.empty();
}

QVector<int> PolylinePlot::selectedPointsIndices() const
{
    QVector<int> indices;
    if (!m_selectedPointsEnabled) {
        return indices;
    }

    indices.reserve(static_cast<int>(m_selectedPointsIndices.size()));
    for (const int idx : m_selectedPointsIndices) {
        if (idx >= 0 && idx < m_points.size()) {
            indices.push_back(idx);
        }
    }
    std::sort(indices.begin(), indices.end());

    return indices;
}

void PolylinePlot::setSelectedPointsIndices(const QVector<int>& indices)
{
    IF_ASSERT_FAILED(m_selectedPointsEnabled) {
        return;
    }

    std::unordered_set<int> validIndices;
    if (m_selectedPointsEnabled) {
        for (const int idx : indices) {
            if (idx >= 0 && idx < m_points.size()) {
                validIndices.insert(idx);
            }
        }
    }

    updateSelectedPointsIndices(std::move(validIndices));
}

void PolylinePlot::clearSelectedPoints()
{
    updateSelectedPointsIndices({});
}

void PolylinePlot::updateSelectedPointsIndices(std::unordered_set<int> indices)
{
    if (m_selectedPointsIndices == indices) {
        return;
    }

    m_selectedPointsIndices = std::move(indices);
    emit selectedPointsChanged();

    update();
}

QColor PolylinePlot::lineColor() const
{
    return m_lineColor;
}

void PolylinePlot::setLineColor(const QColor& c)
{
    if (m_lineColor == c) {
        return;
    }

    m_lineColor = c;
    emit lineColorChanged();
    update();
}

qreal PolylinePlot::lineWidth() const
{
    return m_lineWidth;
}

void PolylinePlot::setLineWidth(qreal w)
{
    if (m_lineWidth == w) {
        return;
    }

    m_lineWidth = w;
    emit lineWidthChanged();

    update();
}

bool PolylinePlot::drawBackground() const
{
    return m_drawBackground;
}

void PolylinePlot::setDrawBackground(bool v)
{
    if (m_drawBackground == v) {
        return;
    }

    m_drawBackground = v;
    emit drawBackgroundChanged();

    update();
}

qreal PolylinePlot::baselineN() const
{
    return m_baselineN;
}

void PolylinePlot::setBaselineN(qreal v)
{
    v = clamp01(v);

    if (m_baselineN == v) {
        return;
    }

    m_baselineN = v;
    emit baselineNChanged();

    update();
}

qreal PolylinePlot::hitRadius() const
{
    return m_hitRadius;
}

void PolylinePlot::setHitRadius(qreal r)
{
    if (m_hitRadius == r) {
        return;
    }

    m_hitRadius = r;
    emit hitRadiusChanged();
}

bool PolylinePlot::isSnapEnabled() const
{
    return m_isSnapEnabled;
}

void PolylinePlot::setIsSnapEnabled(bool v)
{
    if (m_isSnapEnabled == v) {
        return;
    }

    m_isSnapEnabled = v;
    emit isSnapEnabledChanged();
}

qreal PolylinePlot::snapThresholdPx() const
{
    return m_snapThresholdPx;
}

void PolylinePlot::setSnapThresholdPx(qreal v)
{
    if (m_snapThresholdPx == v) {
        return;
    }

    m_snapThresholdPx = v;
    emit snapThresholdPxChanged();
}

bool PolylinePlot::doubleClickDeleteEnabled() const
{
    return m_doubleClickDeleteEnabled;
}

void PolylinePlot::setDoubleClickDeleteEnabled(bool v)
{
    if (m_doubleClickDeleteEnabled == v) {
        return;
    }
    m_doubleClickDeleteEnabled = v;
    emit doubleClickDeleteEnabledChanged();
}

QVector<QPointF> PolylinePlot::points() const
{
    return m_points;
}

void PolylinePlot::setPoints(const QVector<QPointF>& pts)
{
    if (m_points == pts) {
        if (m_points.isEmpty()) {
            updateBaselineFromDefaultValue();

            // invalidate colors under line
            if (!m_colorsUnderLine.empty()) {
                m_colorsUnderLine.clear();
                emit colorsUnderLineChanged();
            }

            update();
        }
        return;
    }
    m_points = pts;
    emit pointsChanged();

    // invalidate colors under line
    if (!m_colorsUnderLine.empty()) {
        m_colorsUnderLine.clear();
        emit colorsUnderLineChanged();
    }

    if (m_points.isEmpty()) {
        updateBaselineFromDefaultValue();
    }

    // if there's pending point, find its index and mark as ready for drag
    if (m_pressed && m_pressedPointIndex == PENDING_POINT_IDX && m_pressedOnLine) {
        if (width() > 0 && height() > 0 && !m_points.isEmpty()) {
            const auto ghostPoint = ghostPointToPolylinePx(m_pressPx);

            QPointF pN(clamp01(ghostPoint.point.x() / width()),
                       1.0 - clamp01(ghostPoint.point.y() / height()));

            const QPointF targetDomain = domainFromNormalized(pN);

            int bestIdx = INVALID_POINT_IDX;
            double bestScore = std::numeric_limits<double>::max();

            for (int i = 0; i < m_points.size(); ++i) {
                const double dx = std::abs(m_points[i].x() - targetDomain.x());
                const double dy = std::abs(m_points[i].y() - targetDomain.y());
                const double score = dx * 1000.0 + dy;
                if (score < bestScore) {
                    bestScore = score;
                    bestIdx = i;
                }
            }

            if (bestIdx >= 0) {
                m_pressedOnPoint = true;
                m_pressedPointIndex = bestIdx;
                m_draggedPointDomain = m_points[bestIdx];
                m_hasDraggedPointDomain = true;
            }
        }
    }

    rebuildVisiblePoints();
}

QVector<QColor> PolylinePlot::colorsUnderLine() const
{
    return m_colorsUnderLine;
}

void PolylinePlot::setColorsUnderLine(const QVector<QColor>& c)
{
    if (m_colorsUnderLine == c) {
        return;
    }

    m_colorsUnderLine = c;
    emit colorsUnderLineChanged();

    update();
}

qreal PolylinePlot::leftEdgeValue() const
{
    if (!m_leftEdgeValue.has_value()) {
        return 0.0;
    }
    return m_leftEdgeValue.value();
}

void PolylinePlot::setLeftEdgeValue(qreal v)
{
    if (m_leftEdgeValue == v) {
        return;
    }

    m_leftEdgeValue = v;
    emit leftEdgeValueChanged();

    rebuildVisiblePoints();
}

void PolylinePlot::resetLeftEdgeValue()
{
    if (!m_leftEdgeValue.has_value()) {
        return;
    }

    m_leftEdgeValue.reset();
    emit leftEdgeValueChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::rightEdgeValue() const
{
    if (!m_rightEdgeValue.has_value()) {
        return 0.0;
    }
    return m_rightEdgeValue.value();
}

void PolylinePlot::setRightEdgeValue(qreal v)
{
    if (m_rightEdgeValue == v) {
        return;
    }

    m_rightEdgeValue = v;
    emit rightEdgeValueChanged();

    rebuildVisiblePoints();
}

void PolylinePlot::resetRightEdgeValue()
{
    if (!m_rightEdgeValue.has_value()) {
        return;
    }

    m_rightEdgeValue.reset();
    emit rightEdgeValueChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::defaultValue() const
{
    return m_defaultValue;
}

void PolylinePlot::setXRangeFrom(qreal v)
{
    if (m_xFrom == v) {
        return;
    }

    m_xFrom = v;
    emit xRangeFromChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::xRangeTo() const
{
    return m_xTo;
}

void PolylinePlot::setXRangeTo(qreal v)
{
    if (m_xTo == v) {
        return;
    }

    m_xTo = v;
    emit xRangeToChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::yRangeFrom() const
{
    return m_yFrom;
}

void PolylinePlot::setYRangeFrom(qreal v)
{
    if (m_yFrom == v) {
        return;
    }

    m_yFrom = v;
    emit yRangeFromChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::yRangeTo() const
{
    return m_yTo;
}

void PolylinePlot::setYRangeTo(qreal v)
{
    if (m_yTo == v) {
        return;
    }

    m_yTo = v;
    emit yRangeToChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::ySplitNormalized() const
{
    return m_ySplitNormalized;
}

void PolylinePlot::setYSplitNormalized(qreal v)
{
    v = clamp01(v);
    if (m_ySplitNormalized == v) {
        return;
    }

    m_ySplitNormalized = v;
    emit ySplitNormalizedChanged();

    rebuildVisiblePoints();
}

qreal PolylinePlot::ySplitValue() const
{
    return m_ySplitValue;
}

void PolylinePlot::setYSplitValue(qreal v)
{
    const qreal low = std::min(m_yFrom, m_yTo);
    const qreal high = std::max(m_yFrom, m_yTo);
    qreal clampedValue = std::clamp(v, low, high);

    if (m_ySplitValue == clampedValue) {
        return;
    }

    m_ySplitValue = clampedValue;
    emit ySplitValueChanged();

    rebuildVisiblePoints();
}

bool PolylinePlot::yAxisInverse() const
{
    return m_yAxisInverse;
}

void PolylinePlot::setYAxisInverse(bool v)
{
    if (m_yAxisInverse == v) {
        return;
    }

    m_yAxisInverse = v;
    emit yAxisInverseChanged();
    rebuildVisiblePoints();
}

bool PolylinePlot::hasActivePoint() const
{
    return m_hasActivePoint;
}

qreal PolylinePlot::activePointX() const
{
    return m_activePointPx.x();
}

qreal PolylinePlot::activePointY() const
{
    return m_activePointPx.y();
}

qreal PolylinePlot::activePointValue() const
{
    return m_activePointValue;
}

void PolylinePlot::setDefaultValue(qreal v)
{
    if (m_defaultValue == v) {
        return;
    }

    m_defaultValue = v;
    emit defaultValueChanged();

    // if there are no points, baseline should reflect defaultY immediately
    if (m_points.isEmpty()) {
        updateBaselineFromDefaultValue();
        rebuildVisiblePoints();
    }
}

qreal PolylinePlot::xRangeFrom() const
{
    return m_xFrom;
}

qreal PolylinePlot::clamp01(qreal v) const
{
    return std::max<qreal>(0.0, std::min<qreal>(1.0, v));
}

QPointF PolylinePlot::clamp01(const QPointF& p) const
{
    return QPointF(clamp01(p.x()), clamp01(p.y()));
}

bool PolylinePlot::hasValidXRange() const
{
    return std::isfinite(m_xFrom) && std::isfinite(m_xTo) && std::abs(m_xTo - m_xFrom) > EPSILON;
}

bool PolylinePlot::hasValidYRange() const
{
    return std::isfinite(m_yFrom) && std::isfinite(m_yTo) && std::abs(m_yTo - m_yFrom) > EPSILON;
}

bool PolylinePlot::hasValidYSplit() const
{
    return hasValidYRange() && !muse::RealIsEqualOrLess(m_ySplitNormalized, 0.0) && !muse::RealIsEqualOrMore(m_ySplitNormalized, 1.0);
}

qreal PolylinePlot::yDomainFromNormalized(qreal yNormalized) const
{
    const qreal n = clamp01(yNormalized);

    // simple linear mapping (no split)
    if (!hasValidYSplit()) {
        return m_yFrom + n * (m_yTo - m_yFrom);
    }

    const qreal splitNormalized = m_ySplitNormalized;
    const qreal splitValue      = m_ySplitValue;

    // first segment (bottom → split)
    if (n <= splitNormalized) {
        if (splitNormalized <= EPSILON) {
            return splitValue;
        }

        const qreal segmentN = n / splitNormalized;
        return m_yFrom + segmentN * (splitValue - m_yFrom);
    }

    // second segment (split → top)
    const qreal secondSegmentSize = 1.0 - splitNormalized;
    if (secondSegmentSize <= EPSILON) {
        return splitValue;
    }

    const qreal segmentN = (n - splitNormalized) / secondSegmentSize;
    return splitValue + segmentN * (m_yTo - splitValue);
}

qreal PolylinePlot::yNormalizedFromDomain(qreal yDomain) const
{
    // simple linear mapping (no split)
    if (!hasValidYSplit()) {
        return (yDomain - m_yFrom) / (m_yTo - m_yFrom);
    }

    const qreal splitNormalized = m_ySplitNormalized;
    const qreal splitValue      = m_ySplitValue;

    const bool increasing = (m_yTo >= m_yFrom);

    const bool isInFirstSegment
        =increasing ? (yDomain <= splitValue)
          : (yDomain >= splitValue);

    // ---- first segment ----
    if (isInFirstSegment) {
        const qreal segmentSize = splitValue - m_yFrom;
        if (std::abs(segmentSize) <= EPSILON) {
            return splitNormalized;
        }

        const qreal segmentN = (yDomain - m_yFrom) / segmentSize;
        return segmentN * splitNormalized;
    }

    // ---- second segment ----
    const qreal segmentSize = m_yTo - splitValue;
    if (std::abs(segmentSize) <= EPSILON) {
        return splitNormalized;
    }

    const qreal segmentN = (yDomain - splitValue) / segmentSize;
    return splitNormalized + segmentN * (1.0 - splitNormalized);
}

void PolylinePlot::updateBaselineFromDefaultValue()
{
    const qreal baseline = normalizedFromDomain(QPointF(m_xFrom, m_defaultValue)).y();
    if (m_baselineN == baseline) {
        return;
    }

    m_baselineN = baseline;
    emit baselineNChanged();
}

void PolylinePlot::updateActivePoint()
{
    const int hoveredDomainIdx = hoveredPointIndex();
    int draggedDisplayDomainIdx = INVALID_POINT_IDX;
    if (m_pressed && m_hasDraggedPointDomain && !m_points.isEmpty()) {
        double bestScore = std::numeric_limits<double>::max();
        for (int i = 0; i < m_points.size(); ++i) {
            const double dx = std::abs(m_points[i].x() - m_draggedPointDomain.x());
            const double dy = std::abs(m_points[i].y() - m_draggedPointDomain.y());
            const double score = dx * 1000.0 + dy;
            if (score < bestScore) {
                bestScore = score;
                draggedDisplayDomainIdx = i;
            }
        }
    }

    // m_pressedPointIndex must stay at the original model index (so consumed neighbors can be restored), but selection indices
    // need to shift when other indices are deleted...
    if (m_selectedPointsEnabled && draggedDisplayDomainIdx >= 0) {
        updateSelectedPointsIndices({ draggedDisplayDomainIdx });
    }

    const int activeDomainIdx = (draggedDisplayDomainIdx >= 0)
                                ? draggedDisplayDomainIdx
                                : ((m_pressedPointIndex >= 0) ? m_pressedPointIndex : hoveredDomainIdx);

    if (activeDomainIdx < 0) {
        if (m_hasActivePoint) {
            m_hasActivePoint = false;
            m_activePointPx = {};
            m_activePointValue = 0.0;
            emit activePointChanged();
        }
        return;
    }

    QPointF activeN;
    bool found = false;
    for (int i = 0; i < m_pointsNVisible.size() && i < m_visibleToDomainIndex.size(); ++i) {
        if (m_visibleToDomainIndex[i] == activeDomainIdx) {
            activeN = m_pointsNVisible[i];
            found = true;
            break;
        }
    }

    if (!found) {
        if (m_hasActivePoint) {
            m_hasActivePoint = false;
            m_activePointPx = {};
            m_activePointValue = 0.0;
            emit activePointChanged();
        }
        return;
    }

    const QPointF newPx(toPxX(this, activeN.x()), toPxY(this, activeN.y()));
    const qreal newValue = (draggedDisplayDomainIdx >= 0 && m_hasDraggedPointDomain)
                           ? m_draggedPointDomain.y()
                           : m_points[activeDomainIdx].y();
    const bool changed = (!m_hasActivePoint
                          || newPx != m_activePointPx
                          || std::abs(newValue - m_activePointValue) > EPSILON);

    m_hasActivePoint = true;
    m_activePointPx = newPx;
    m_activePointValue = newValue;

    if (changed) {
        emit activePointChanged();
    }
}

QPointF PolylinePlot::normalizedFromDomain(const QPointF& p) const
{
    if (!hasValidXRange() || !hasValidYRange()) {
        return clamp01(QPointF(0.0, 0.0));
    }

    const qreal xN = (p.x() - m_xFrom) / (m_xTo - m_xFrom);
    qreal yN = clamp01(yNormalizedFromDomain(p.y()));

    if (m_yAxisInverse) {
        yN = 1.0 - yN;
    }

    return clamp01(QPointF(xN, yN));
}

QPointF PolylinePlot::domainFromNormalized(const QPointF& pN) const
{
    if (!hasValidXRange() || !hasValidYRange()) {
        return QPointF(m_xFrom, m_yFrom);
    }

    const qreal x = m_xFrom + clamp01(pN.x()) * (m_xTo - m_xFrom);

    qreal yT = clamp01(pN.y());
    if (m_yAxisInverse) {
        yT = 1.0 - yT;
    }
    const qreal y = yDomainFromNormalized(yT);

    return QPointF(x, y);
}

QVector<QPointF> PolylinePlot::normalizedFromDomain(const QVector<QPointF>& pts) const
{
    QVector<QPointF> out;
    out.reserve(pts.size());
    for (const auto& p : pts) {
        out.push_back(normalizedFromDomain(p));
    }

    return out;
}

QVector<QPointF> PolylinePlot::domainFromNormalized(const QVector<QPointF>& ptsN) const
{
    QVector<QPointF> out;
    out.reserve(ptsN.size());
    for (const auto& pN : ptsN) {
        out.push_back(domainFromNormalized(pN));
    }

    return out;
}

void PolylinePlot::rebuildVisiblePoints()
{
    m_pointsNVisible.clear();
    m_visibleToDomainIndex.clear();

    const double xRange = (m_xTo - m_xFrom);
    const double yRange = (m_yTo - m_yFrom);

    if (width() <= 0 || height() <= 0 || std::abs(xRange) <= 0 || std::abs(yRange) <= 0) {
        if (m_points.isEmpty()) {
            updateBaselineFromDefaultValue();
        }
        update();
        return;
    }

    if (m_points.isEmpty()) {
        updateBaselineFromDefaultValue();
        // with no points the line is flat on the baseline, unless there are edge values to draw it between
        if (!m_leftEdgeValue && !m_rightEdgeValue) {
            update();
            return;
        }
    }

    struct P {
        QPointF p;
        int idx;
    };

    QVector<P> sortedPointsWithIndexes;
    sortedPointsWithIndexes.reserve(m_points.size());
    for (int i = 0; i < m_points.size(); ++i) {
        sortedPointsWithIndexes.push_back({ m_points[i], i });
    }
    std::sort(sortedPointsWithIndexes.begin(), sortedPointsWithIndexes.end(),
              [](const P& a, const P& b) { return a.p.x() < b.p.x(); });

    auto normY = [&](double yAbs) {
        double yn = yNormalizedFromDomain(yAbs);
        if (m_yAxisInverse) {
            yn = 1.0 - yn;
        }
        return yn;
    };

    // interpolate at window edges
    QVector<QPointF> sortedPointsN;
    sortedPointsN.reserve(sortedPointsWithIndexes.size());
    for (const auto& it : sortedPointsWithIndexes) {
        sortedPointsN.push_back(QPointF(it.p.x(), normY(it.p.y())));
    }

    // Synthetic boundary points must be interpolated in rendered Y-space.
    // Interpolating in domain Y breaks continuity for split mappings
    // (e.g. segments crossing 0 dB split value).

    // An edge value overrides the value "natural" edge value (if set)...
    auto edgeYN = [&](const std::optional<qreal>& edgeValue, const std::optional<qreal>& otherEdgeValue, double x) {
        if (edgeValue.has_value()) {
            return normY(edgeValue.value());
        }
        if (sortedPointsN.isEmpty()) {
            return normY(otherEdgeValue.value());
        }
        return valueAtX(sortedPointsN, x);
    };

    const double yAt0N = edgeYN(m_leftEdgeValue, m_rightEdgeValue, m_xFrom);
    const double yAt1N = edgeYN(m_rightEdgeValue, m_leftEdgeValue, m_xTo);

    // NOTE: synthetic boundary points are added just outside the visible range
    // so the polyline draws correctly: they allow horizontal segments
    // before the first real point and after the last real point. Especially in
    // cases where polyline is currently visible only partially the screen.
    // These are rendering-only points (no corresponding domain index).

    // left boundary (synthetic)
    m_pointsNVisible.push_back(QPointF(-0.1, yAt0N));
    m_visibleToDomainIndex.push_back(INVALID_POINT_IDX);

    // interior real points
    for (const auto& it : sortedPointsWithIndexes) {
        const auto& p = it.p;
        // NOTE: build visible points with a margin so points directly at the edges
        // of container do not flash on re-paint
        if (p.x() < (m_xFrom - BOUNDARY_MARGIN) || p.x() > (m_xTo + BOUNDARY_MARGIN)) {
            continue;
        }
        const double xN = (p.x() - m_xFrom) / xRange;
        m_pointsNVisible.push_back(QPointF(std::clamp(xN, 0.0, 1.0), normY(p.y())));
        m_visibleToDomainIndex.push_back(it.idx);
    }

    // right boundary (synthetic)
    m_pointsNVisible.push_back(QPointF(1.1, yAt1N));
    m_visibleToDomainIndex.push_back(INVALID_POINT_IDX);

    updateActivePoint();
    update();
}

QVector<QPointF> PolylinePlot::polylinePx() const
{
    QVector<QPointF> pts;

    if (width() <= 0 || height() <= 0) {
        return pts;
    }

    // 0 or 1 point -> horizontal baseline
    if (m_pointsNVisible.size() < 2) {
        qreal yN = m_baselineN;
        if (m_pointsNVisible.size() == 1) {
            yN = m_pointsNVisible[0].y();
        }
        yN = clamp01(yN);

        const qreal y = toPxY(this, yN);
        pts.push_back(QPointF(0.0, y));
        pts.push_back(QPointF(width(), y));

        return pts;
    }

    // 2+ points -> polyline
    QVector<QPointF> sorted = m_pointsNVisible;
    std::sort(sorted.begin(), sorted.end(),
              [](const QPointF& a, const QPointF& b) { return a.x() < b.x(); });

    const QPointF firstN = sorted.front();
    const QPointF lastN  = sorted.back();

    const qreal firstYpx = toPxY(this, firstN.y());
    const qreal lastYpx  = toPxY(this, lastN.y());

    pts.reserve(sorted.size() + 2);

    // left horizontal segment start
    pts.push_back(QPointF(0.0, firstYpx));

    // actual points
    for (const auto& pN : sorted) {
        if (pN.x() < 0.0 || pN.x() > 1.0) {
            // ignore synthetic boundary points
            continue;
        }
        pts.push_back(QPointF(toPxX(this, clamp01(pN.x())),
                              toPxY(this, pN.y())));
    }

    // right horizontal segment end
    pts.push_back(QPointF(width(), lastYpx));

    return pts;
}

bool PolylinePlot::isNearLinePx(const QPointF& px) const
{
    const auto pts = polylinePx();
    if (pts.size() < 2) {
        return false;
    }

    qreal best = std::numeric_limits<qreal>::max();
    for (int i = 0; i < pts.size() - 1; ++i) {
        best = std::min(best, pointToSegmentDistance(px, pts[i], pts[i + 1]));
    }
    return best <= m_hitRadius;
}

int PolylinePlot::pointIndexAtPx(const QPointF& px) const
{
    // search in visible points, skip synthetic boundary points
    for (int i = 0; i < m_pointsNVisible.size(); ++i) {
        const int domainIdx = (i < m_visibleToDomainIndex.size()) ? m_visibleToDomainIndex[i] : INVALID_POINT_IDX;
        if (domainIdx < 0) {
            continue;
        }

        QPointF pN = m_pointsNVisible[i];
        const qreal x = toPxX(this, pN.x());
        const qreal y = toPxY(this, pN.y());
        const qreal dx = px.x() - x;
        const qreal dy = px.y() - y;
        if ((dx * dx + dy * dy) <= (m_hitRadius * m_hitRadius)) {
            return domainIdx;
        }
    }

    return INVALID_POINT_IDX;
}

int PolylinePlot::hoveredPointIndex() const
{
    // NOTE: the last hover position means nothing once the cursor has left.
    // A hidden item can't be hovered either, and it may get no hover leave:
    // this also covers an item taken out of its parent, e.g. a list
    // delegate being destroyed, which Qt treats as not visible
    if (!m_hovered || !isVisible()) {
        return INVALID_POINT_IDX;
    }

    return pointIndexAtPx(m_hoverPx);
}

GhostPoint PolylinePlot::ghostPointToPolylinePx(const QPointF& px) const
{
    GhostPoint best;

    const auto pts = polylinePx();
    if (pts.size() < 2) {
        best.point = px;
        best.distToSegment = std::numeric_limits<qreal>::max();
        return best;
    }

    for (int i = 0; i < pts.size() - 1; ++i) {
        const auto res = ghostPointToSegmentDistance(px, pts[i], pts[i + 1]);
        if (res.distToSegment < best.distToSegment) {
            best = res;
        }
    }

    return best;
}

QPointF PolylinePlot::snapToNeighbor(qreal dragPxX, QPointF pDomain) const
{
    if (!m_isSnapEnabled || !m_hasDraggedPointDomain || m_points.size() < 2) {
        return pDomain;
    }

    // Find the dragged point's actual current index in m_points (which may
    // have shifted after neighbor consumption) without modifying
    // m_pressedPointIndex — the model needs that to stay at the original
    // value so it can restore consumed points when dragging back.
    int currentIdx = -1;
    double bestDist = std::numeric_limits<double>::max();
    for (int i = 0; i < m_points.size(); ++i) {
        const double dx = std::abs(m_points[i].x() - m_draggedPointDomain.x());
        const double dy = std::abs(m_points[i].y() - m_draggedPointDomain.y());
        const double dist = dx + dy;
        if (dist < bestDist) {
            bestDist = dist;
            currentIdx = i;
        }
    }

    if (currentIdx < 0) {
        return pDomain;
    }

    // Snap close to — but not exactly onto — a neighbor.
    // Can't have multiple automation points at the exact same timepoint.
    static constexpr double SNAP_EPSILON = 1e-9;

    if (currentIdx + 1 < m_points.size()) {
        const qreal neighborPxX = toPxX(this, normalizedFromDomain(m_points[currentIdx + 1]).x());
        if (std::abs(dragPxX - neighborPxX) <= m_snapThresholdPx) {
            pDomain.setX(m_points[currentIdx + 1].x() - SNAP_EPSILON);
        }
    }

    if (currentIdx > 0) {
        const qreal neighborPxX = toPxX(this, normalizedFromDomain(m_points[currentIdx - 1]).x());
        if (std::abs(dragPxX - neighborPxX) <= m_snapThresholdPx) {
            pDomain.setX(m_points[currentIdx - 1].x() + SNAP_EPSILON);
        }
    }

    return pDomain;
}

void PolylinePlot::updateCursor()
{
    const bool interactive = m_hoveredOnLine || m_pressed || (m_pressedPointIndex >= 0);

    if (interactive) {
        setCursor(Qt::CrossCursor);
    } else {
        unsetCursor();
    }
}

void PolylinePlot::resetGestureState()
{
    m_pressed = false;
    m_pressedOnLine = false;
    m_pressedOnPoint = false;
    m_pressedPointIndex = INVALID_POINT_IDX;
    m_hasDraggedPointDomain = false;
    m_hoveredOnLine = false;
    m_draggedPointDomain = {};
    m_movedSincePress = false;
    m_pressPx = QPointF(0.0, 0.0);

    updateCursor();
    updateActivePoint();
    update();
}

void PolylinePlot::geometryChange(const QRectF& newG, const QRectF& oldG)
{
    QQuickPaintedItem::geometryChange(newG, oldG);
    if (newG.size() != oldG.size()) {
        rebuildVisiblePoints();
    }
}

void PolylinePlot::drawLinesAndFillUnder(QPainter* painter) const
{
    const auto pts = polylinePx();
    if (pts.size() < 2) {
        return;
    }

    QPen pen(m_lineColor);
    pen.setWidthF(m_lineWidth);
    pen.setJoinStyle(Qt::MiterJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);

    const qreal baselinePxY = toPxY(this, m_baselineN);

    for (int i = 0; i < pts.size() - 1; ++i) {
        if (i < m_colorsUnderLine.size()) {
            // fill area under line
            const QVector<QPointF> areaUnderLine {
                QPointF(pts[i].x(), baselinePxY), // bottom left
                pts[i], // top left
                pts[i + 1], // top right
                QPointF(pts[i + 1].x(), baselinePxY), // bottom right
            };
            QPainterPath path;
            path.addPolygon(QPolygonF(areaUnderLine));
            painter->fillPath(path, m_colorsUnderLine.at(i));
        }
        // draw line
        painter->drawLine(pts[i], pts[i + 1]);
    }
}

void PolylinePlot::paintPoint(QPainter* painter, const PolylinePointStyle* style, const QPointF& centre, bool useHoveredStyle) const
{
    IF_ASSERT_FAILED(painter && style) {
        return;
    }

    const qreal centerRadius = useHoveredStyle ? style->centerRadiusHovered() : style->centerRadius();
    const QColor centerColor = useHoveredStyle ? style->centerColorHovered() : style->centerColor();

    const qreal middleRingWidth = useHoveredStyle ? style->middleRingWidthHovered() : style->middleRingWidth();
    const QColor middleRingColor = useHoveredStyle ? style->middleRingColorHovered() : style->middleRingColor();

    const qreal outlineWidth = useHoveredStyle ? style->outlineWidthHovered() : style->outlineWidth();
    const QColor outlineColor = useHoveredStyle ? style->outlineColorHovered() : style->outlineColor();

    if (middleRingWidth > 0.0) {
        const qreal middleRadius = centerRadius + middleRingWidth;
        const qreal outerRadius = middleRadius + outlineWidth;

        painter->setPen(Qt::NoPen);

        painter->setBrush(outlineColor);
        painter->drawEllipse(centre, outerRadius, outerRadius);

        painter->setBrush(middleRingColor);
        painter->drawEllipse(centre, middleRadius, middleRadius);

        painter->setBrush(centerColor);
        painter->drawEllipse(centre, centerRadius, centerRadius);
        return;
    }

    painter->setPen(Qt::NoPen);
    painter->setBrush(centerColor);
    painter->drawEllipse(centre, centerRadius, centerRadius);

    if (outlineWidth > 0.0) {
        QPen pen(outlineColor);
        pen.setWidthF(outlineWidth);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(centre, centerRadius, centerRadius);
    }
}

void PolylinePlot::paint(QPainter* painter)
{
    if (!painter) {
        return;
    }

    painter->setRenderHint(QPainter::Antialiasing, antialiasing());

    // draw background overlay
    if (m_drawBackground) {
        QColor overlay = uiConfiguration()->currentTheme().extra["black_color"].value<QColor>();
        overlay.setAlphaF(0.25);

        painter->setPen(Qt::NoPen);
        painter->setBrush(overlay);
        painter->drawRect(boundingRect());
    }

    // draw lines and fill area underneath
    drawLinesAndFillUnder(painter);

    // draw points
    IF_ASSERT_FAILED(m_standardPointStyle && m_ghostPointStyle && m_selectedPointStyle) {
        return;
    }

    const int n = m_pointsNVisible.size();
    const int hoveredIndex = hoveredPointIndex();
    for (int i = 0; i < n; ++i) {
        QPointF pN = m_pointsNVisible[i];
        const QPointF centre(toPxX(this, pN.x()), toPxY(this, pN.y()));

        const int domainIdx = (i < m_visibleToDomainIndex.size()) ? m_visibleToDomainIndex[i] : INVALID_POINT_IDX;
        const bool isSelected = m_selectedPointsEnabled && domainIdx >= 0 && muse::contains(m_selectedPointsIndices, domainIdx);
        const bool isHovered = !(m_pressed && isSelected) && domainIdx >= 0 && domainIdx == hoveredIndex;

        const PolylinePointStyle* style = isSelected ? m_selectedPointStyle : m_standardPointStyle;
        paintPoint(painter, style, centre, /*useHoveredStyle*/ isHovered);
    }

    // draw hover ghost point
    if (m_ghostPointsEnabled && m_hoveredOnLine && m_pressedPointIndex < 0) {
        QPointF hp = m_hoverGhostPx;

        if (m_pointsNVisible.size() < 2) {
            const qreal yN = (m_pointsNVisible.size() == 1) ? m_pointsNVisible[0].y() : m_baselineN;
            hp.setY(toPxY(this, yN));
        }

        if (pointIndexAtPx(hp) < 0 && isNearLinePx(hp)) {
            paintPoint(painter, m_ghostPointStyle, hp, /*useHoveredStyle*/ false);
        }
    }
}

void PolylinePlot::hoverMoveEvent(QHoverEvent* e)
{
    // NOTE: even if mouse is still, Qt produces hoverMoveEvents constantly
    if (m_hovered && m_hoverPx == e->position()) {
        // IMPORTANT: let through hover events (otherwise double-click
        // clip selection may be broken)
        e->ignore();
        return;
    }

    m_hovered = true;
    m_hoverPx = e->position();

    const bool nearPoint = (pointIndexAtPx(m_hoverPx) >= 0);

    bool nearLine = false;
    if (m_ghostPointsEnabled) {
        const auto proj = ghostPointToPolylinePx(m_hoverPx);
        nearLine = (proj.distToSegment <= m_hitRadius);

        if (m_pointsNVisible.size() >= 2) {
            m_hoverGhostPx = proj.point;
        } else {
            m_hoverGhostPx = m_hoverPx;
        }
    } else {
        // nearLine is still required for updateCursor (m_hoveredOnLine) and to accept events, but
        // if ghost points are disabled we can skip the m_hoverGhostPx logic...
        nearLine = isNearLinePx(m_hoverPx);
    }

    m_hoveredOnLine = (nearPoint || nearLine);
    updateCursor();

    updateActivePoint();
    update();

    // IMPORTANT: only consume hover when automation is actually interactive.
    // Otherwise let underlying ClipItem hover area keep containsMouse=true,
    // so itemHovered stays correct for selection/double-click logic.
    if (nearPoint || nearLine || m_pressed || m_pressedPointIndex >= 0) {
        e->accept();
    } else {
        e->ignore();
    }
}

void PolylinePlot::hoverLeaveEvent(QHoverEvent* e)
{
    Q_UNUSED(e);
    m_hovered = false;
    m_hoveredOnLine = false;
    updateCursor();
    updateActivePoint();
    update();
}

void PolylinePlot::mousePressEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) {
        e->ignore();
        return;
    }

    const int pointIndex = pointIndexAtPx(e->position());
    const bool onPoint = pointIndex >= 0;
    const bool onLine  = isNearLinePx(e->position());

    if (onPoint && m_selectedPointsEnabled && pointIndex < m_points.size()) {
        updateSelectedPointsIndices({ pointIndex });
    } else {
        clearSelectedPoints();
    }

    // NOTE: allow clicks on the points and lines only
    if (!onPoint && !onLine) {
        e->ignore();
        return;
    }

    resetGestureState();

    e->accept();
    updateCursor();

    m_pressed = true;
    m_pressPx = e->position();

    if (onPoint) {
        m_pressedOnPoint = true;
        m_pressedPointIndex = pointIndex;
        if (m_pressedPointIndex >= 0 && m_pressedPointIndex < m_points.size()) {
            m_draggedPointDomain = m_points[m_pressedPointIndex];
            m_hasDraggedPointDomain = true;
        }
        updateActivePoint();
        return;
    }

    if (onLine) {
        m_pressedOnLine = true;
        m_pressedPointIndex = PENDING_POINT_IDX;
        m_pressedOnPoint = false;

        if (width() > 0 && height() > 0) {
            const auto ghostPoint = ghostPointToPolylinePx(e->position());

            QPointF pN(clamp01(ghostPoint.point.x() / width()),
                       1.0 - clamp01(ghostPoint.point.y() / height()));

            const QPointF pDomain = domainFromNormalized(pN);
            emit pointAdded(pDomain.x(), pDomain.y(), /*completed*/ false);
        }

        updateActivePoint();
        return;
    }
}

void PolylinePlot::mouseMoveEvent(QMouseEvent* e)
{
    if (!m_pressed) {
        e->ignore();
        return;
    }

    e->accept();

    const QPointF pos = e->position();
    if (!m_movedSincePress && (pos - m_pressPx).manhattanLength() > MOVE_THRESHOLD) {
        m_movedSincePress = true;
    }

    if (!m_movedSincePress) {
        return;
    }

    // drag point (2+ points only)
    if (m_pressedPointIndex >= 0) {
        if (width() <= 0 || height() <= 0) {
            return;
        }

        QPointF pN(pos.x() / width(), 1.0 - (pos.y() / height()));
        pN = clamp01(pN);

        const QPointF pDomain = snapToNeighbor(pos.x(), domainFromNormalized(pN));

        m_draggedPointDomain = pDomain;
        m_hasDraggedPointDomain = true;
        emit pointMoved(m_pressedPointIndex, pDomain.x(), pDomain.y(), /*completed*/ false);
        updateActivePoint();

        return;
    }
}

void PolylinePlot::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton || !m_pressed) {
        e->ignore();
        return;
    }
    e->accept();

    const bool isClick = !m_movedSincePress;
    const QPointF rel = e->position();

    // commit point drag
    if (!isClick && m_pressedPointIndex >= 0) {
        QPointF pN(rel.x() / width(), 1.0 - (rel.y() / height()));
        pN = clamp01(pN);

        const QPointF pDomain = snapToNeighbor(rel.x(), domainFromNormalized(pN));

        m_draggedPointDomain = pDomain;
        m_hasDraggedPointDomain = true;
        emit pointMoved(m_pressedPointIndex, pDomain.x(), pDomain.y(), /*completed*/ true);
        emit interactionFinished();
        resetGestureState();
        return;
    }

    // click-without-drag on line: finalize the point that was added during press
    if (isClick && m_pressedOnLine && m_pressedPointIndex >= 0 && m_pressedPointIndex < m_points.size()) {
        const QPointF pDomain = m_points[m_pressedPointIndex];
        emit pointAdded(pDomain.x(), pDomain.y(), /*completed*/ true);
    }

    emit interactionFinished();
    resetGestureState();
}

void PolylinePlot::mouseDoubleClickEvent(QMouseEvent* e)
{
    if (!m_doubleClickDeleteEnabled || e->button() != Qt::LeftButton) {
        e->ignore();
        return;
    }

    const int idx = pointIndexAtPx(e->position());
    if (idx < 0) {
        e->ignore();
        return;
    }

    e->accept();

    emit pointRemoved(idx, /*completed*/ true);
    emit interactionFinished();

    resetGestureState();
}
