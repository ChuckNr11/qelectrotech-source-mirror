/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "terminalicons.h"

#include <TerminalStrip/realterminal.h>

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QPolygonF>

#include <functional>

namespace
{
	constexpr int base_size = 16;

		///One icon from a painter function, painted at 1x and 2x
	QIcon makeIcon(const std::function<void(QPainter &)> &paint)
	{
		QIcon icon_;
		for (int factor_ : {1, 2}) {
			QPixmap pixmap_(base_size * factor_, base_size * factor_);
			pixmap_.fill(Qt::transparent);
			QPainter painter_(&pixmap_);
			painter_.setRenderHint(QPainter::Antialiasing, true);
			painter_.scale(factor_, factor_);
			paint(painter_);
			painter_.end();
			pixmap_.setDevicePixelRatio(factor_);
			icon_.addPixmap(pixmap_);
		}
		return icon_;
	}

	void drawTerminal(QPainter &painter_, const QColor &main,
					  const QColor &stripe, bool reserve)
	{
		const QPalette palette_ = QApplication::palette();
		const QColor text_ = palette_.color(QPalette::WindowText);
		QColor fallback_ = palette_.color(QPalette::Mid);
		if (!fallback_.isValid()) {
			fallback_ = QColor(140, 140, 140);
		}
		const QColor fill_ = main.isValid() ? main : fallback_;
		const QColor outline_ = reserve ? fill_ : text_;

		QPen pin_pen_(outline_, 1.4, reserve ? Qt::DashLine : Qt::SolidLine);
		pin_pen_.setCapStyle(Qt::RoundCap);
		painter_.setPen(pin_pen_);
		painter_.drawLine(QPointF(8, 1.5), QPointF(8, 3.5));
		painter_.drawLine(QPointF(8, 12.5), QPointF(8, 14.5));

		const QRectF body_(3.5, 3.5, 9, 9);
		QPainterPath path_;
		path_.addEllipse(body_);

		if (!reserve) {
			painter_.fillPath(path_, fill_);
			if (stripe.isValid()) {
				painter_.save();
				painter_.setClipPath(path_);
				QPolygonF wedge_;
				wedge_ << QPointF(12.5, 3.5) << QPointF(12.5, 12.5)
					   << QPointF(3.5, 12.5) << QPointF(3.5, 8);
				painter_.setPen(Qt::NoPen);
				painter_.setBrush(stripe);
				painter_.drawPolygon(wedge_);
				painter_.restore();
			}
			QPen border_(text_, 1.0);
			painter_.setPen(border_);
			painter_.drawPath(path_);
		} else {
			QColor tint_ = fill_;
			tint_.setAlpha(50);
			painter_.fillPath(path_, tint_);
			QPen border_(outline_, 1.2, Qt::DashLine);
			painter_.setPen(border_);
			painter_.drawPath(path_);
		}
	}

	void drawListGlyph(QPainter &painter_, const QPalette &palette_)
	{
		const QColor text_ = palette_.color(QPalette::WindowText);
		const QColor accent_ = palette_.color(QPalette::Highlight);
		QPen pen_(text_, 1.4);
		pen_.setCapStyle(Qt::RoundCap);
		painter_.setPen(pen_);
		for (int y_ : {4, 8, 12}) {
			painter_.drawLine(QPointF(7, y_), QPointF(14, y_));
		}
		painter_.setPen(Qt::NoPen);
		painter_.setBrush(accent_);
		for (int y_ : {4, 8, 12}) {
			painter_.drawEllipse(QPointF(2.8, y_), 1.4, 1.4);
		}
	}

	void drawTriangle(QPainter &painter_, const QPalette &palette_, bool point_down)
	{
		const QColor text_ = palette_.color(QPalette::WindowText);
		QPen pen_(text_, 1.4);
		pen_.setJoinStyle(Qt::MiterJoin);
		painter_.setPen(pen_);
		painter_.setBrush(Qt::NoBrush);
		QPolygonF triangle_;
		if (point_down) {
			triangle_ << QPointF(3.5, 4.5) << QPointF(12.5, 4.5)
					  << QPointF(8, 11.5);
		} else {
			triangle_ << QPointF(3.5, 11.5) << QPointF(12.5, 11.5)
					  << QPointF(8, 4.5);
		}
		painter_.drawPolygon(triangle_);
	}
}

namespace TerminalIcons
{
	QIcon terminal(const QColor &main, const QColor &stripe, bool reserve)
	{
		return makeIcon([main, stripe, reserve](QPainter &painter_) {
			drawTerminal(painter_, main, stripe, reserve);
		});
	}

	QIcon terminal(const QSharedPointer<RealTerminal> &real)
	{
		if (!real) {
			return terminal(QColor(), QColor(), true);
		}
		return terminal(real->color(), real->stripeColor(), real->isSpare());
	}

	QIcon newTerminal()
	{
		return makeIcon([](QPainter &painter_) {
			const QPalette palette_ = QApplication::palette();
			const QColor accent_ = palette_.color(QPalette::Highlight);
			painter_.setPen(QPen(palette_.color(QPalette::WindowText), 1.2));
			painter_.setBrush(Qt::NoBrush);
			painter_.drawEllipse(QRectF(1.5, 1.5, 13, 13));
			QPen plus_pen_(accent_, 2.0);
			plus_pen_.setCapStyle(Qt::RoundCap);
			painter_.setPen(plus_pen_);
			painter_.drawLine(QPointF(8, 4.5), QPointF(8, 11.5));
			painter_.drawLine(QPointF(4.5, 8), QPointF(11.5, 8));
		});
	}

	QIcon numbering()
	{
		return makeIcon([](QPainter &painter_) {
			drawListGlyph(painter_, QApplication::palette());
		});
	}

	QIcon expand()
	{
			//Unfold: hollow triangle with the point down
		return makeIcon([](QPainter &painter_) {
			drawTriangle(painter_, QApplication::palette(), true);
		});
	}

	QIcon collapse()
	{
			//Fold: hollow triangle with the point up
		return makeIcon([](QPainter &painter_) {
			drawTriangle(painter_, QApplication::palette(), false);
		});
	}

	QIcon settings()
	{
			//Settings: three dots
		return makeIcon([](QPainter &painter_) {
			const QPalette palette_ = QApplication::palette();
			painter_.setPen(Qt::NoPen);
			painter_.setBrush(palette_.color(QPalette::WindowText));
			for (qreal x_ : {4.0, 8.0, 12.0}) {
				painter_.drawEllipse(QPointF(x_, 8.0), 1.4, 1.4);
			}
		});
	}
}
