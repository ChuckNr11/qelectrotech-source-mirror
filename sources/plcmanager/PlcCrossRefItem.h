// SPDX-License-Identifier: GPL-2.0-or-later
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
#ifndef PLCCROSSREFITEM_H
#define PLCCROSSREFITEM_H

#include <QGraphicsObject>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QString>

class Element;
class PlcBoundElement;
class QETProject;

/**
	Cross-reference text under a bound PLC display element. It lists the
	related overview placements (on a resolved channel) or the resolved
	channel placements (on an overview) using the project's "plc"
	XRefProperties formulas. Double-clicking a reference jumps to its
	element. The item is derived from the model placements and is not
	written to the project XML.
*/
class PlcCrossRefItem : public QGraphicsObject
{
	Q_OBJECT

	public:
		enum { Type = UserType + 1010 };
		explicit PlcCrossRefItem(PlcBoundElement *element);

		int type() const override {return Type;}
		QRectF boundingRect() const override;
		QPainterPath shape() const override;

		void updateReferences();
		QString text() const {return m_text;}
		QList<Element *> targetElements() const;
		bool hasReferences() const {return !m_targets.isEmpty();}
		bool jumpAt(const QPointF &position);

	protected:
		void paint(QPainter *painter,
				   const QStyleOptionGraphicsItem *option,
				   QWidget *widget) override;
		void mouseDoubleClickEvent(
				QGraphicsSceneMouseEvent *event) override;
		void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;
		void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

	private:
		void connectProject();
		void autoPos();

		PlcBoundElement *m_element = nullptr;
		QString m_text;
		QList<QPointer<Element>> m_targets;
		QList<QRectF> m_hit_rects;
		QRectF m_bounding_rect;
		QList<QMetaObject::Connection> m_project_connections;
		QList<QMetaObject::Connection> m_target_connections;
		QPointer<QETProject> m_connected_project;
		int m_hovered = -1;
		bool m_updating = false;
};

#endif // PLCCROSSREFITEM_H
