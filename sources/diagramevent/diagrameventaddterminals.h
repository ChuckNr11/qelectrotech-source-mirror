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
#ifndef DIAGRAMEVENTADDTERMINALS_H
#define DIAGRAMEVENTADDTERMINALS_H

#include "diagrameventinterface.h"

#include <QPointF>
#include <QVector>
#include <QUuid>

class DiagramEventAddElement;
class Element;

/**
	@brief The DiagramEventAddTerminals class
	Place terminals dragged from the terminal navigator on a folio, one
	after another. Each left click places the current terminal and makes
	the next one follow the mouse; right click, double click or Escape
	stops the sequence while the terminals already placed stay on the folio.
*/
class DiagramEventAddTerminals : public DiagramEventInterface
{
	Q_OBJECT

	public:
		DiagramEventAddTerminals(Diagram *diagram,
								 const QVector<QUuid> &uuids,
								 const QPointF &pos);
		~DiagramEventAddTerminals() override;

		void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
		void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
		void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
		void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
		void wheelEvent(QGraphicsSceneWheelEvent *event) override;
		void keyPressEvent(QKeyEvent *event) override;

			/// The terminal preview that currently follows the mouse
		Element *pendingElement() const;

	private:
		bool startCurrent();
		void deleteCurrent();
		void afterCurrentEvent();

		QVector<QUuid> m_uuids;
		int m_index = 0;
		QPointF m_pos;
		DiagramEventAddElement *m_current = nullptr;
		bool m_current_placed = false;
};

#endif // DIAGRAMEVENTADDTERMINALS_H
