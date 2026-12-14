/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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
#include <gtest/gtest.h>

#include <QPainter>
#include <QImage>
#include <QFontMetricsF>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextLayout>
#include <QAbstractTextDocumentLayout>

#include "draw/painter.h"

#include "draw/internal/qpainterprovider.h"

using namespace muse;
using namespace muse::draw;

class Draw_PainterTests : public ::testing::Test
{
public:
};

static QPainter* getUnderlyingQPainter(const Painter* painter)
{
    return dynamic_cast<QPainterProvider*>(painter->provider().get())->qpainter();
}

TEST_F(Draw_PainterTests, Painter_FromNewQPainter)
{
    //! GIVEN New QPainter
    QImage pd(100, 100, QImage::Format_ARGB32_Premultiplied);
    QPainter qp(&pd);

    //! DO Create Painter from it
    Painter painter(&qp, "test");

    //! CHECK
    EXPECT_EQ(getUnderlyingQPainter(&painter), &qp);

    EXPECT_EQ(painter.worldTransform(), Transform());
    EXPECT_EQ(painter.provider()->transform(), Transform());

    //! DO Modify Painter
    painter.setWorldTransform(Transform(1, 2, 3, 4, 5, 6));

    //! CHECK The changes should have been propagated to QPainter
    EXPECT_EQ(painter.worldTransform(), Transform(1, 2, 3, 4, 5, 6));
    EXPECT_EQ(qp.transform(), QTransform(1, 2, 3, 4, 5, 6));
}

TEST_F(Draw_PainterTests, Painter_FromExistingQPainter)
{
    //! GIVEN QPainter that is already modified
    QImage pd(100, 100, QImage::Format_ARGB32_Premultiplied);
    QPainter qp(&pd);
    qp.setTransform(QTransform(1, 2, 3, 4, 5, 6));

    //! DO Create Painter from it
    Painter painter(&qp, "test");

    //! CHECK
    EXPECT_EQ(getUnderlyingQPainter(&painter), &qp);

    //! CHECK Painter should have inherited these changes
    EXPECT_EQ(painter.worldTransform(), Transform(1, 2, 3, 4, 5, 6));
    EXPECT_EQ(painter.provider()->transform(), Transform(1, 2, 3, 4, 5, 6));

    //! DO Modify Painter
    painter.setWorldTransform(Transform(4, 5, 6, 7, 8, 9));

    //! CHECK The changes should have been propagated to QPainter
    EXPECT_EQ(painter.worldTransform(), Transform(4, 5, 6, 7, 8, 9));
    EXPECT_EQ(painter.provider()->transform(), Transform(4, 5, 6, 7, 8, 9));
}

TEST_F(Draw_PainterTests, Painter_ViewportAndWindow)
{
    //! GIVEN Painter
    QImage pd(100, 100, QImage::Format_ARGB32_Premultiplied);
    QPainter qp(&pd);
    Painter painter(&qp, "test");

    //! DO Set viewport and window
    painter.setWindow(RectF(0.0, 0.0, 4.0, 4.0));
    painter.setViewport(RectF(0.0, 0.0, 2.0, 1.0));

    //! CHECK The transformation of the QPainter should be updated accordingly
    Transform expectedViewTransform(0.5, 0.0, 0.0, 0.25, 0.0, 0.0);
    EXPECT_EQ(painter.provider()->transform(), expectedViewTransform);

    //! GIVEN Transform
    Transform worldTransform(1, 2, 3, 4, 5, 6);

    //! DO Modify the world transform too
    painter.setWorldTransform(worldTransform);

    //! CHECK The transformation of the QPainter should be updated accordingly
    EXPECT_EQ(painter.provider()->transform(), worldTransform * expectedViewTransform);
}

TEST_F(Draw_PainterTests, Painter_SaveRestore)
{
    //! GIVEN Painter
    QImage pd(100, 100, QImage::Format_ARGB32_Premultiplied);
    QPainter qp(&pd);
    Painter painter(&qp, "test");

    //! DO Set properties
    painter.setWindow(RectF(0.0, 0.0, 4.0, 4.0));
    painter.setViewport(RectF(0.0, 0.0, 2.0, 1.0));

    Transform worldTransform(1, 2, 3, 4, 5, 6);
    painter.setWorldTransform(worldTransform);

    //! CHECK Properties should be set correctly
    Transform expectedViewTransform(0.5, 0.0, 0.0, 0.25, 0.0, 0.0);
    EXPECT_EQ(painter.provider()->transform(), worldTransform * expectedViewTransform);

    //! DO Save
    painter.save();

    //! DO Set new properties
    painter.setWindow(RectF(0.0, 0.0, 16.0, 15.0));
    painter.setViewport(RectF(0.0, 0.0, 4.0, 3.0));

    Transform newWorldTransform(1, 2, 3, 4, 5, 6);
    painter.setWorldTransform(newWorldTransform);

    //! CHECK Properties should be set correctly
    Transform newExpectedViewTransform(0.25, 0.0, 0.0, 0.2, 0.0, 0.0);
    EXPECT_EQ(painter.provider()->transform(), newWorldTransform * newExpectedViewTransform);

    //! DO Restore
    painter.restore();

    //! CHECK Properties should be restored correctly
    EXPECT_EQ(painter.window(), RectF(0.0, 0.0, 4.0, 4.0));
    EXPECT_EQ(painter.viewport(), RectF(0.0, 0.0, 2.0, 1.0));
    EXPECT_EQ(painter.worldTransform(), worldTransform);

    EXPECT_EQ(painter.provider()->transform(), worldTransform * expectedViewTransform);
}

static QImage newHtmlCanvas()
{
    QImage image(300, 60, QImage::Format_ARGB32_Premultiplied);
    image.setDotsPerMeterX(3780); // 96 dpi
    image.setDotsPerMeterY(3780);
    image.fill(Qt::white);
    return image;
}

static QImage renderHtmlReference(const Font& font, int pixelSize, const QString& html, const QPointF& baseline)
{
    QImage image = newHtmlCanvas();
    QPainter qp(&image);

    QFont f = font.toQFont();
    f.setPixelSize(pixelSize);

    QTextDocument doc;
    doc.setDefaultFont(f);
    doc.setUseDesignMetrics(true);
    doc.setHtml(html);
    doc.setTextWidth(-1);
    doc.setDocumentMargin(0);

    doc.size(); // forces the layout
    const QTextLine line = doc.firstBlock().layout()->lineAt(0);
    qp.translate(baseline.x(), baseline.y() - line.y() - line.ascent());
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, qp.pen().color());
    doc.documentLayout()->draw(&qp, context);
    return image;
}

TEST_F(Draw_PainterTests, Painter_DrawHtml_RoundsPixelSize)
{
    //! GIVEN A point size which is a fractional pixel size at 96 dpi: 11pt = 14.67px
    Font font(u"Arial", Font::Type::Text);
    font.setPointSizeF(11.0);

    const String html(u"see <a href=\"https://example.com\">https://example.com</a>");

    //! DO Draw HTML
    QImage image = newHtmlCanvas();
    {
        QPainter qp(&image);
        Painter painter(&qp, "test");
        EXPECT_TRUE(painter.canDrawHtml());

        painter.provider()->setFont(font);
        painter.provider()->drawHtml(PointF(5.0, 30.0), html);
    }

    //! CHECK The pixel size is rounded, not truncated
    const QImage rounded = renderHtmlReference(font, 15, html.toQString(), QPointF(5.0, 30.0));
    const QImage truncated = renderHtmlReference(font, 14, html.toQString(), QPointF(5.0, 30.0));
    ASSERT_NE(rounded, truncated);
    EXPECT_EQ(image, rounded);
}

TEST_F(Draw_PainterTests, Painter_DrawHtml_UsesPenColor)
{
    //! GIVEN A red pen
    Font font(u"Arial", Font::Type::Text);
    font.setPointSizeF(20.0);

    //! DO Draw HTML with plain text in front of a link
    QImage image = newHtmlCanvas();
    {
        QPainter qp(&image);
        Painter painter(&qp, "test");
        painter.setPen(Color(255, 0, 0));
        painter.provider()->setFont(font);
        painter.provider()->drawHtml(PointF(5.0, 40.0), u"AAAA <a href=\"https://x.org\">x.org</a>");
    }

    //! CHECK The plain text is red, not the application palette's text colour
    QFont f = font.toQFont();
    f.setPixelSize(27); // 20pt at 96 dpi
    const int plainTextEnd = 5 + static_cast<int>(QFontMetricsF(f).horizontalAdvance("AAAA"));

    int redPixels = 0;
    int darkPixels = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < plainTextEnd; ++x) {
            const QColor c = image.pixelColor(x, y);
            redPixels += c.red() > 200 && c.green() < 80;
            darkPixels += c.red() < 128;
        }
    }

    EXPECT_GT(redPixels, 0);
    EXPECT_EQ(darkPixels, 0);
}

//! The lowest row with ink left of `right`
static int inkBottom(const QImage& image, int right)
{
    for (int y = image.height() - 1; y >= 0; --y) {
        for (int x = 0; x < right; ++x) {
            if (image.pixelColor(x, y).red() < 128) {
                return y;
            }
        }
    }
    return -1;
}

TEST_F(Draw_PainterTests, Painter_DrawHtml_KeepsBaselineOfTallerLine)
{
    Font font(u"Arial", Font::Type::Text);
    font.setPointSizeF(12.0);

    auto render = [&font](const String& html) {
        QImage image = newHtmlCanvas();
        QPainter qp(&image);
        Painter painter(&qp, "test");
        painter.setPen(Color(0, 0, 0));
        painter.provider()->setFont(font);
        painter.provider()->drawHtml(PointF(5.0, 45.0), html);
        return image;
    };

    //! DO Draw 'x' alone and in a line made taller by a bigger glyph, as a fallback font would
    const QImage alone = render(u"x");
    const QImage taller = render(u"x <span style=\"font-size: 40px;\">x</span>");

    //! CHECK Both sit on the same baseline
    ASSERT_GE(inkBottom(alone, 12), 0);
    EXPECT_EQ(inkBottom(taller, 12), inkBottom(alone, 12));
}

//! The column of the rightmost ink
static int inkRight(const QImage& image)
{
    for (int x = image.width() - 1; x >= 0; --x) {
        for (int y = 0; y < image.height(); ++y) {
            if (image.pixelColor(x, y).red() < 128) {
                return x;
            }
        }
    }
    return -1;
}

TEST_F(Draw_PainterTests, Painter_DrawHtml_TabStopsMatchDrawText)
{
    Font font(u"Arial", Font::Type::Text);
    font.setPointSizeF(12.0); // 16px at 96 dpi

    auto render = [&font](bool html) {
        QImage image = newHtmlCanvas();
        QPainter qp(&image);
        Painter painter(&qp, "test");
        painter.setPen(Color(0, 0, 0));
        painter.provider()->setFont(font);
        if (html) {
            painter.provider()->drawHtml(PointF(5.0, 40.0), u"<span style=\"white-space: pre;\">a\tx.org</span>");
        } else {
            painter.provider()->drawText(PointF(5.0, 40.0), u"a\tx.org");
        }
        return image;
    };

    //! CHECK The text after the tab ends where drawText() puts it
    EXPECT_NEAR(inkRight(render(true)), inkRight(render(false)), 2);
}
