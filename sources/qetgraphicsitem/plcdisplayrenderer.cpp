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
#include "plcdisplayrenderer.h"

#include <qetapp.h>

#include <QPainter>

#include <algorithm>

namespace {

qreal rowHeight(const ElementData::PlcMasterData &data)
{
	return data.rowHeight > 0 ? data.rowHeight : 8.0;
}

bool isOutput(ElementData::PlcIOType type)
{
	return type == ElementData::SortieDigitale
		|| type == ElementData::SortieAnalogique
		|| type == ElementData::SortieUniverselle;
}

	/**
		The IO rows a display draws: every row but the ones marked as
		an unused channel, which are kept in the data and left out of
		the drawing, in the order they were entered.
	*/
QList<int> visibleRows(const ElementData::PlcMasterData &data)
{
	QList<int> rows;
	for (int i = 0; i < data.ios.size(); ++i) {
		if (!data.ios.at(i).hidden) {
			rows.append(i);
		}
	}
	return rows;
}

	/**
		The modules of the rack overview, in slot order: the distinct
		module numbers of the rows which belong to one.
	*/
QList<int> moduleIndices(const ElementData::PlcMasterData &data)
{
	QList<int> modules;
	for (int row : visibleRows(data)) {
		const int module = data.ios.at(row).moduleIndex;
		if (module >= 0 && !modules.contains(module)) {
			modules.append(module);
		}
	}
	std::sort(modules.begin(), modules.end());
	return modules;
}

	/**
		The name a module is drawn with: its label if it has one,
		and its number otherwise.
	*/
QString moduleLabelFor(const ElementData::PlcMasterData &data, int module)
{
	if (module < 0) {
		return QString();
	}
	const QString label = data.moduleLabels.value(module);
	if (!label.isEmpty()) {
		return label;
	}
	return QObject::tr("Module %1").arg(module);
}

QFont headerFont(const ElementData::PlcMasterData &data)
{
	QFont font = data.headerFont;
	if (font.family().isEmpty()) {
		font = QETApp::diagramTextsFont();
		font.setBold(true);
	}
	return font;
}

QFont cellFont(const ElementData::PlcMasterData &data)
{
	QFont font = data.cellFont;
	if (font.family().isEmpty()) {
		font = QETApp::diagramTextsFont();
	}
	return font;
}

	/**
		One row of the module box: a channel row of the IO table, or
		one of the box's supply terminals, with the side its terminal
		sits on.
	*/
struct BoxRow {
	bool supply = false;
	int index = 0;   ///< index into ios (a visible row) or supply_rows
};

QString rowSide(const ElementData::PlcMasterData &data, int row)
{
	const auto &io = data.ios.at(row);
	if (!io.side.isEmpty()) {
		return io.side;
	}
	if (data.box_settings.splitSides && isOutput(io.type)) {
		return QStringLiteral("right");
	}
	return QStringLiteral("left");
}

	/**
		The rows one side of the box draws: its supply terminals
		first, then its channels.
	*/
QList<BoxRow> boxRows(const ElementData::PlcMasterData &data, const QString &side)
{
	QList<BoxRow> rows;
	const auto &box = data.box_settings;
	for (int i = 0; i < box.supply_rows.size(); ++i) {
		QString row_side = box.supply_rows.at(i).side;
		if (row_side.isEmpty()) {
			row_side = QStringLiteral("left");
		}
		if (row_side == side) {
			rows.append(BoxRow{true, i});
		}
	}
	for (int row : visibleRows(data)) {
		if (rowSide(data, row) == side) {
			rows.append(BoxRow{false, row});
		}
	}
	return rows;
}

	/// All rows in the order they were entered, supply terminals first
QList<BoxRow> allBoxRows(const ElementData::PlcMasterData &data)
{
	QList<BoxRow> rows;
	for (int i = 0; i < data.box_settings.supply_rows.size(); ++i) {
		rows.append(BoxRow{true, i});
	}
	for (int row : visibleRows(data)) {
		rows.append(BoxRow{false, row});
	}
	return rows;
}

QString sideOf(const ElementData::PlcMasterData &data, const BoxRow &brow)
{
	if (brow.supply) {
		QString side = data.box_settings.supply_rows.at(brow.index).side;
		return side.isEmpty() ? QStringLiteral("left") : side;
	}
	return rowSide(data, brow.index);
}

	/**
		The box draws one stack per side when a text zone beside or
		inside the frame is in use, and the plain full-width stack of
		a symbol written before the zones existed otherwise.
	*/
bool zoneMode(const ElementData::PlcMasterData &data)
{
	const auto &box = data.box_settings;
	return !box.leftOuterTemplate.isEmpty()
		|| !box.leftInnerTemplate.isEmpty()
		|| !box.rightInnerTemplate.isEmpty()
		|| !box.rightOuterTemplate.isEmpty();
}

	/**
		The name the box is drawn with: the label of the module every
		channel belongs to, and nothing when they differ.
	*/
QString boxModuleLabel(const ElementData::PlcMasterData &data)
{
	int module = -2;
	for (int row : visibleRows(data)) {
		const int row_module = data.ios.at(row).moduleIndex;
		if (module == -2) {
			module = row_module;
		} else if (module != row_module) {
			return QString();
		}
	}
	return moduleLabelFor(data, module);
}

	/**
		One row's text, from the template of its side -- the row
		template when that side has none -- with the placeholders of
		the row filled in.
	*/
QString rowText(const ElementData::PlcMasterData &data, const BoxRow &brow,
				const QString &side, const QStringList &cross_refs)
{
	const auto &box = data.box_settings;
	QString tmpl;
	if (side == QLatin1String("right")) {
		tmpl = box.rightInnerTemplate;
	} else {
		tmpl = box.leftInnerTemplate;
	}
	if (tmpl.isEmpty()) {
		tmpl = box.rowTemplate;
	}
	if (tmpl.isEmpty()) {
		tmpl = QStringLiteral("%label  %address  %function");
	}

	if (brow.supply) {
		const auto &supply = box.supply_rows.at(brow.index);
		ElementData::PlcIO io;
		io.type = ElementData::EntreeUniverselle;
		io.address = supply.text;
		io.terminals = QStringList() << supply.terminal;
		return PlcDisplayRenderer::expand(tmpl, io, -1, boxModuleLabel(data),
			supply.crossRef);
	}
	const auto &io = data.ios.at(brow.index);
	return PlcDisplayRenderer::expand(tmpl, io, brow.index,
		moduleLabelFor(data, io.moduleIndex), cross_refs.value(brow.index));
}

	/**
		The text beside the box: the template of the row's side. A
		"|" in the template splits it into the block drawn at the
		outer edge and the block drawn against the border, as the
		signal names and references of a card overview are placed.
	*/
void drawOuterText(QPainter *painter, const ElementData::PlcMasterData &data,
				   const BoxRow &brow, const QString &side,
				   const QRectF &outer_rect, const QStringList &cross_refs)
{
	const auto &box = data.box_settings;
	QString tmpl = side == QLatin1String("right")
		? box.rightOuterTemplate : box.leftOuterTemplate;
	if (tmpl.isEmpty()) {
		return;
	}

	const bool right = side == QLatin1String("right");
	const int bar = tmpl.indexOf(QLatin1Char('|'));
	const Qt::Alignment near_border = right
		? (Qt::AlignLeft | Qt::AlignVCenter)
		: (Qt::AlignRight | Qt::AlignVCenter);
	const Qt::Alignment outer_edge = right
		? (Qt::AlignRight | Qt::AlignVCenter)
		: (Qt::AlignLeft | Qt::AlignVCenter);

	auto text_of = [&](const QString &part) {
		if (brow.supply) {
			const auto &supply = box.supply_rows.at(brow.index);
			ElementData::PlcIO io;
			io.type = ElementData::EntreeUniverselle;
			io.address = supply.text;
			io.terminals = QStringList() << supply.terminal;
			return PlcDisplayRenderer::expand(part, io, -1,
				boxModuleLabel(data), supply.crossRef);
		}
		const auto &io = data.ios.at(brow.index);
		return PlcDisplayRenderer::expand(part, io, brow.index,
			moduleLabelFor(data, io.moduleIndex), cross_refs.value(brow.index));
	};

	painter->save();
	painter->setClipRect(outer_rect, Qt::IntersectClip);
	if (bar >= 0) {
		const QString edge = text_of(tmpl.left(bar).trimmed());
		const QString border = text_of(tmpl.mid(bar + 1).trimmed());
		if (!edge.isEmpty()) {
			painter->drawText(outer_rect, outer_edge | Qt::TextWordWrap, edge);
		}
		if (!border.isEmpty()) {
			painter->drawText(outer_rect, near_border | Qt::TextWordWrap, border);
		}
	} else {
		painter->drawText(outer_rect, near_border | Qt::TextWordWrap,
						  text_of(tmpl));
	}
	painter->restore();
}

	/**
		The mark on the frame where a channel's terminal sits: the
		stub of a symbol written before the marks existed, or a
		small square or circle around it.
	*/
void drawStub(QPainter *painter, const QPointF &at, const QString &side);

void drawRowMark(QPainter *painter, const ElementData::PlcMasterData &data,
				 const QPointF &at, const QString &side)
{
	const QRectF around(at.x() - 1.5, at.y() - 1.5, 3.0, 3.0);
	switch (data.box_settings.terminalMark) {
		case ElementData::BoxMarkCircle:
			painter->save();
			painter->setBrush(Qt::white);
			painter->drawEllipse(around);
			painter->restore();
			break;
		case ElementData::BoxMarkSquare:
			painter->save();
			painter->setBrush(Qt::white);
			painter->drawRect(around);
			painter->restore();
			break;
		case ElementData::BoxMarkNone:
			drawStub(painter, at, side);
			break;
	}
}

	/// A small open contact mark beside a channel's terminal
void drawContactMark(QPainter *painter, const QPointF &at, const QString &side)
{
	const qreal d = side == QLatin1String("right") ? -1.0 : 1.0;
	painter->drawLine(QPointF(at.x(), at.y()), QPointF(at.x() + d * 2.0, at.y()));
	painter->drawLine(QPointF(at.x() + d * 2.0, at.y()),
					  QPointF(at.x() + d * 4.5, at.y() - 2.0));
	painter->drawLine(QPointF(at.x() + d * 4.5, at.y()),
					  QPointF(at.x() + d * 6.5, at.y()));
}

	/// Height of the area the channel rows take up
qreal rowsAreaHeight(const ElementData::PlcMasterData &data, int cols)
{
	const qreal rh = rowHeight(data);
	auto stack_height = [cols, rh](int count) {
		return (count + cols - 1) / cols * rh;
	};
	if (zoneMode(data)) {
		return qMax(stack_height(boxRows(data, QStringLiteral("left")).size()),
					stack_height(boxRows(data, QStringLiteral("right")).size()));
	}
	return stack_height(allBoxRows(data).size());
}

	/**
		The address range of one module: the address of its first row
		up to the address of its last one.
	*/
QString addressRange(const ElementData::PlcMasterData &data, int module)
{
	QString first;
	QString last;
	for (int row : visibleRows(data)) {
		const auto &io = data.ios.at(row);
		if (io.moduleIndex != module || io.address.isEmpty()) {
			continue;
		}
		if (first.isEmpty()) {
			first = io.address;
		}
		last = io.address;
	}
	if (first.isEmpty()) {
		return QString();
	}
	if (first == last) {
		return first;
	}
	return first + QStringLiteral(" – ") + last;
}

	/// The rack overview's title, already expanded; empty when there
	/// is nothing to title the frame with
QString rackTitle(const ElementData::PlcMasterData &data)
{
	const QList<int> modules = moduleIndices(data);
	if (modules.isEmpty()) {
		return QString();
	}
	const QList<int> rows = visibleRows(data);
	const int first_module = modules.first();
	QString tmpl = data.rack_settings.titleTemplate;
	if (tmpl.isEmpty()) {
		tmpl = QStringLiteral("%module");
	}
	int first_row = -1;
	for (int row : rows) {
		if (data.ios.at(row).moduleIndex == first_module) {
			first_row = row;
			break;
		}
	}
	const QString label = modules.size() == 1
		? moduleLabelFor(data, first_module) : QString();
	return PlcDisplayRenderer::expand(tmpl, data.ios.at(qMax(first_row, 0)),
		qMax(first_row, 0), label, QString());
}

	/// A terminal stub: a short mark crossing the box border
void drawStub(QPainter *painter, const QPointF &at, const QString &side)
{
	const qreal dx = side == QLatin1String("right") ? 2.0 : -2.0;
	painter->drawLine(QPointF(at.x() - dx, at.y()), QPointF(at.x() + dx, at.y()));
}

}

/**
	@brief PlcDisplayRenderer::expand
	Expand the placeholders of \p tmpl for the IO row \p index of
	\p data: %address, %function, %comment, %type, %label, %xref,
	%rang, %module and %slot, where \p module_label is the name of
	the row's module and \p cross_ref what the row's slave is drawn
	with. %% is a literal percent sign.
*/
QString PlcDisplayRenderer::expand(const QString &tmpl,
								   const ElementData::PlcIO &io, int index,
								   const QString &module_label,
								   const QString &cross_ref)
{
	QString out = tmpl;
	out.replace(QStringLiteral("%%"), QStringLiteral("\x01"));
	out.replace(QStringLiteral("%address"), io.address);
	out.replace(QStringLiteral("%function"), io.functionText);
	out.replace(QStringLiteral("%comment"), io.comment);
	out.replace(QStringLiteral("%type"),
				ElementData::translatedPlcIOType(io.type));
	out.replace(QStringLiteral("%label"),
				io.effectiveTerminals().join(QStringLiteral(", ")));
	out.replace(QStringLiteral("%xref"), cross_ref);
	out.replace(QStringLiteral("%rang"), QString::number(index + 1));
	out.replace(QStringLiteral("%module"), module_label);
	out.replace(QStringLiteral("%slot"),
				io.moduleIndex >= 0 ? QString::number(io.moduleIndex)
									: QString());
	out.replace(QStringLiteral("\x01"), QStringLiteral("%"));
	return out;
}

/**
	@brief PlcDisplayRenderer::boxSize
	The size the module box needs: the outer text zones, the title
	band, the rows of the channels and supply terminals, the supply
	row of a box which has none listed, and the footer band when
	there is one.
*/
QSizeF PlcDisplayRenderer::boxSize(const ElementData::PlcMasterData &data)
{
	const auto &box = data.box_settings;
	const qreal rh = rowHeight(data);
	const int cols = qBound(1, box.columnsPerSide, 2);
	qreal height = qMax(box.headerHeight, 0.0) + rowsAreaHeight(data, cols);
	if (box.supply_rows.isEmpty() && box.showSupplyRow) {
		height += rh;
	}
	if (!box.footerTemplate.isEmpty()) {
		height += rh + 2.0;
	}

	qreal width = qMax(box.width, 10.0);
	if (!box.leftOuterTemplate.isEmpty()) {
		width += qMax(box.outerZoneWidth, 0.0);
	}
	if (!box.rightOuterTemplate.isEmpty()) {
		width += qMax(box.outerZoneWidth, 0.0);
	}
	return QSizeF(width, height);
}

/**
	@brief PlcDisplayRenderer::drawBox
	Draw the module box with its top left corner at \p anchor: a
	frame with the title band on top and the footer band at the
	bottom, one row per channel and supply terminal -- each with its
	terminal mark on the left or the right border -- and the text
	zones beside the frame. With a text zone in use each side draws
	its rows in its own stack, up to two columns wide.
*/
void PlcDisplayRenderer::drawBox(QPainter *painter,
								 const ElementData::PlcMasterData &data,
								 const QPointF &anchor,
								 const QStringList &cross_refs)
{
	if (!painter) {
		return;
	}

	const auto &box = data.box_settings;
	const QSizeF size = boxSize(data);
	const qreal rh = rowHeight(data);
	const int cols = qBound(1, box.columnsPerSide, 2);
	const bool zones = zoneMode(data);
	const qreal left_outer = box.leftOuterTemplate.isEmpty()
		? 0.0 : qMax(box.outerZoneWidth, 0.0);
	const qreal right_outer = box.rightOuterTemplate.isEmpty()
		? 0.0 : qMax(box.outerZoneWidth, 0.0);
	const QRectF frame(anchor.x() + left_outer, anchor.y(),
					   size.width() - left_outer - right_outer, size.height());
	const QPen border_pen(Qt::black, 0.5);
	const QList<int> rows = visibleRows(data);

	painter->save();
	painter->setPen(border_pen);
	painter->setBrush(Qt::NoBrush);
	painter->drawRect(frame);

		// Title band
	const QRectF header(frame.x(), frame.y(), frame.width(), box.headerHeight);
	if (box.headerHeight > 0) {
		painter->save();
		painter->setPen(Qt::NoPen);
		painter->setBrush(QColor(220, 220, 220));
		painter->drawRect(header);
		painter->restore();

		painter->setPen(border_pen);
		painter->drawLine(header.bottomLeft(), header.bottomRight());

		QString title;
		if (!rows.isEmpty()) {
			const auto &first = data.ios.at(rows.first());
			QString tmpl = box.titleTemplate;
			if (tmpl.isEmpty()) {
				tmpl = QStringLiteral("%module");
			}
			title = expand(tmpl, first, rows.first(),
				moduleLabelFor(data, first.moduleIndex),
				cross_refs.value(rows.first()));
		}
		painter->setFont(headerFont(data));
		painter->drawText(header.adjusted(1, 0, -1, 0), Qt::AlignCenter, title);
	}

	painter->setFont(cellFont(data));
	const qreal rows_y = frame.y() + box.headerHeight;

		// One row: the mark on the border, the text inside the box
		// and the text beside it
	auto draw_row = [&](const BoxRow &brow, const QRectF &inner_rect,
						const QRectF &outer_rect) {
		const QString side = sideOf(data, brow);
		const qreal border_x = side == QLatin1String("right")
			? frame.right() : frame.left();
		const QPointF mark_at(border_x, inner_rect.y() + rh / 2.0);
		drawRowMark(painter, data, mark_at, side);
		if (box.channelMark == ElementData::BoxChannelMarkContact) {
			drawContactMark(painter, mark_at, side);
		}

		const QRectF text_rect = side == QLatin1String("right")
			? inner_rect.adjusted(1, 0, -3, 0)
			: inner_rect.adjusted(3, 0, -1, 0);
		painter->save();
		painter->setClipRect(text_rect, Qt::IntersectClip);
		painter->drawText(text_rect,
			(side == QLatin1String("right") ? Qt::AlignRight : Qt::AlignLeft)
				| Qt::AlignVCenter | Qt::TextWordWrap,
			rowText(data, brow, side, cross_refs));
		painter->restore();

		drawOuterText(painter, data, brow, side, outer_rect, cross_refs);
	};

	auto outer_rect_for = [&](const QString &side, qreal y) {
		return side == QLatin1String("right")
			? QRectF(frame.right() + 2, y, right_outer - 2, rh)
			: QRectF(anchor.x(), y, left_outer - 2, rh);
	};

	if (zones) {
			// Each side draws its rows in its own stack, beside the
			// text zone of its side
		const QList<QList<BoxRow>> stacks{
			boxRows(data, QStringLiteral("left")),
			boxRows(data, QStringLiteral("right"))};
		const QList<QString> sides{QStringLiteral("left"),
								   QStringLiteral("right")};
		for (int s = 0; s < 2; ++s) {
			const QList<BoxRow> &stack = stacks.at(s);
			const QString &side = sides.at(s);
			const int chunk = qMax(1, (stack.size() + cols - 1) / cols);
			const qreal col_span = frame.width() / 2.0 / cols;
			for (int i = 0; i < stack.size(); ++i) {
				const int col = i / chunk;
				const int in_col = i % chunk;
				const qreal x = side == QLatin1String("right")
					? frame.right() - (col + 1) * col_span
					: frame.left() + col * col_span;
				const QRectF inner_rect(x, rows_y + in_col * rh, col_span, rh);
				draw_row(stack.at(i), inner_rect,
						 outer_rect_for(side, inner_rect.y()));
			}
		}
	} else {
			// One full-width stack, the layout every box drew before
			// the text zones existed
		const QList<BoxRow> stack = allBoxRows(data);
		const int chunk = qMax(1, (stack.size() + cols - 1) / cols);
		const qreal col_span = frame.width() / cols;
		for (int i = 0; i < stack.size(); ++i) {
			const int col = i / chunk;
			const int in_col = i % chunk;
			const QRectF inner_rect(frame.x() + col * col_span,
									rows_y + in_col * rh, col_span, rh);
			if (in_col > 0) {
				painter->setPen(border_pen);
				painter->drawLine(inner_rect.topLeft(), inner_rect.topRight());
			}
			draw_row(stack.at(i), inner_rect,
					 outer_rect_for(sideOf(data, stack.at(i)), inner_rect.y()));
		}
	}

	qreal y = rows_y + rowsAreaHeight(data, cols);

		// The supply row of a box which has no supply terminals listed
	if (box.supply_rows.isEmpty() && box.showSupplyRow) {
		const QRectF supply(frame.x(), y, frame.width(), rh);
		painter->setPen(border_pen);
		painter->drawLine(supply.topLeft(), supply.topRight());
		drawStub(painter, QPointF(supply.left(), y + rh / 2.0),
				 QStringLiteral("left"));
		drawStub(painter, QPointF(supply.right(), y + rh / 2.0),
				 QStringLiteral("right"));
		QString label = box.supplyLabel;
		if (label.isEmpty()) {
			label = QObject::tr("L+   M   FE", "PLC box supply terminals");
		}
		painter->drawText(supply.adjusted(3, 0, -3, 0),
						  Qt::AlignCenter | Qt::TextWordWrap, label);
		y += rh;
	}
	Q_UNUSED(y)

		// Footer band
	if (!box.footerTemplate.isEmpty()) {
		const QRectF footer(frame.x(), frame.bottom() - rh - 2.0,
							frame.width(), rh + 2.0);
		painter->setPen(border_pen);
		painter->drawLine(footer.topLeft(), footer.topRight());
		QString footer_text;
		if (!rows.isEmpty()) {
			const auto &first = data.ios.at(rows.first());
			footer_text = expand(box.footerTemplate, first, rows.first(),
				boxModuleLabel(data), cross_refs.value(rows.first()));
		}
		painter->drawText(footer.adjusted(1, 0, -1, 0),
						  Qt::AlignCenter | Qt::TextWordWrap, footer_text);
	}

	painter->restore();
}

/**
	@brief PlcDisplayRenderer::rackSize
	The size the rack overview needs: the title band, the frame's
	padding and one plate per module.
*/
QSizeF PlcDisplayRenderer::rackSize(const ElementData::PlcMasterData &data)
{
	const auto &rack = data.rack_settings;
	const qreal pad = 4.0;
	const qreal plate_w = qMax(rack.slotWidth, 10.0);
	const qreal plate_h = qMax(rack.slotHeight, 10.0);
	const int modules = moduleIndices(data).size();
	const qreal width = 2 * pad + qMax(modules, 1) * plate_w;
	const qreal title_h = rackTitle(data).isEmpty()
		? 0.0 : rowHeight(data) + 2.0;
	const qreal height = title_h + 2 * pad + plate_h;
	return QSizeF(width, height);
}

/**
	@brief PlcDisplayRenderer::drawRack
	Draw the one-line rack overview with its top left corner at
	\p anchor: a frame titled at the top, with one plate per module
	in slot order. The plates carry the module's name and, if it is
	shown, its address range; the channels themselves are left to the
	slaves on the folios.
*/
void PlcDisplayRenderer::drawRack(QPainter *painter,
								  const ElementData::PlcMasterData &data,
								  const QPointF &anchor)
{
	if (!painter) {
		return;
	}

	const auto &rack = data.rack_settings;
	const QList<int> modules = moduleIndices(data);
	const QList<int> rows = visibleRows(data);
	const qreal pad = 4.0;
	const qreal plate_w = qMax(rack.slotWidth, 10.0);
	const qreal plate_h = qMax(rack.slotHeight, 10.0);

		// The title band only takes room when there is a title
	const QString title = rackTitle(data);
	const qreal title_h = title.isEmpty() ? 0.0 : rowHeight(data) + 2.0;
	const QSizeF size = rackSize(data);
	const QRectF frame(anchor, size);
	const QPen border_pen(Qt::black, 0.5);

	painter->save();
	painter->setPen(border_pen);
	painter->setBrush(Qt::NoBrush);
	painter->drawRect(frame);

	if (title_h > 0) {
		const QRectF header(frame.x(), frame.y(), frame.width(), title_h);
		painter->save();
		painter->setPen(Qt::NoPen);
		painter->setBrush(QColor(220, 220, 220));
		painter->drawRect(header);
		painter->restore();
		painter->setPen(border_pen);
		painter->drawLine(header.bottomLeft(), header.bottomRight());
		painter->setFont(headerFont(data));
		painter->drawText(header.adjusted(1, 0, -1, 0), Qt::AlignCenter, title);
	}

		// One plate per module, in slot order
	painter->setFont(cellFont(data));
	qreal x = frame.x() + pad;
	const qreal y = frame.y() + title_h + pad;
	for (int module : modules) {
		const QRectF plate(x, y, plate_w, plate_h);
		painter->setPen(border_pen);
		painter->setBrush(Qt::NoBrush);
		painter->drawRect(plate);

		int first_row = -1;
		for (int row : rows) {
			if (data.ios.at(row).moduleIndex == module) {
				first_row = row;
				break;
			}
		}
		QString tmpl = rack.plateTemplate;
		if (tmpl.isEmpty()) {
			tmpl = QStringLiteral("%module");
		}
		const QString text = expand(tmpl, data.ios.at(qMax(first_row, 0)),
			qMax(first_row, 0), moduleLabelFor(data, module), QString());

		QRectF text_rect = plate.adjusted(1, 1, -1, -1);
		if (rack.showAddressRange) {
			const QString range = addressRange(data, module);
			if (!range.isEmpty()) {
				QRectF range_rect = text_rect;
				range_rect.setTop(text_rect.bottom() - rowHeight(data));
				text_rect.setBottom(range_rect.top());
				painter->save();
				painter->setClipRect(range_rect, Qt::IntersectClip);
				painter->drawText(range_rect,
								  Qt::AlignCenter | Qt::TextWordWrap, range);
				painter->restore();
			}
		}
		painter->save();
		painter->setClipRect(text_rect, Qt::IntersectClip);
		painter->drawText(text_rect, Qt::AlignCenter | Qt::TextWordWrap, text);
		painter->restore();

		x += plate_w;
	}

	painter->restore();
}
