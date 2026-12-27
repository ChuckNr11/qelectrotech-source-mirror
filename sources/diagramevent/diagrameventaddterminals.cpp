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
#include "diagrameventaddterminals.h"
#include "diagrameventaddelement.h"

#include <TerminalNavigator/terminalnavigator.h>
#include <TerminalNavigator/UndoCommand/placeterminalcommand.h>
#include <TerminalStrip/UndoCommand/jointerminalscommand.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <ElementsCollection/elementslocation.h>
#include <diagram.h>
#include <qetgraphicsitem/element.h>
#include <qetgraphicsitem/terminalelement.h>
#include <qetproject.h>

#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneWheelEvent>
#include <QKeyEvent>
#include <QPointer>

DiagramEventAddTerminals::DiagramEventAddTerminals(
		Diagram *diagram, const QVector<QUuid> &uuids, const QPointF &pos) :
	DiagramEventInterface(diagram),
	m_uuids(uuids),
	m_pos(pos)
{
	m_running = startCurrent();
}

DiagramEventAddTerminals::~DiagramEventAddTerminals()
{
	deleteCurrent();
}

bool DiagramEventAddTerminals::startCurrent()
{
	if (!m_diagram || !m_diagram->project() || m_diagram->isReadOnly()) {
		return false;
	}
	QETProject *project_ = m_diagram->project();
	while (m_index < m_uuids.size())
	{
		const QUuid uuid_ = m_uuids.at(m_index);
		const auto real_ = TerminalNavigator::realTerminalForUuid(project_, uuid_);
		TerminalStrip *strip_ = real_ ? real_->parentStrip() : nullptr;
		if (!real_ || !strip_) {
			++m_index;
			continue;
		}
		const ElementsLocation symbol_ = TerminalNavigator::terminalSymbolFor(project_);
		if (!symbol_.isElement() || !symbol_.exist()) {
			++m_index;
			continue;
		}

		QSharedPointer<RealTerminal> head_;
		if (!real_->isSpare()) {
			head_ = real_->isJoinedDrawing() ? real_->blockHead() : real_;
			const auto head_block_ = head_ ? head_->physicalTerminal()
										   : QSharedPointer<PhysicalTerminal>();
			if (!head_ || head_->isSpare() || !head_->element()
				|| !head_block_ || head_block_->terminalStrip() != strip_
				|| head_block_->isJoinedDrawing(head_)) {
				++m_index;
				continue;
			}
		}

		ElementsLocation location_(symbol_);
		auto *place_ = new DiagramEventAddElement(location_, m_diagram, m_pos);
		if (!place_->isRunning()) {
			delete place_;
			++m_index;
			continue;
		}
		m_current_placed = false;
		if (real_->isSpare())
		{
			QPointer<TerminalStrip> strip_ptr_ = strip_;
			const auto spare_ = real_;
			place_->placeOnce([this, spare_, strip_ptr_](Element *placed,
														 QUndoCommand *undo) {
				m_current_placed = true;
				auto *terminal_ = qobject_cast<TerminalElement *>(placed);
				if (!terminal_ || !strip_ptr_ || !spare_) {
					return;
				}
				TerminalNavigator::applyDataToElement(placed, spare_->spareData());
				if (terminal_->realTerminal()) {
					new PlaceTerminalCommand(strip_ptr_, spare_,
											 terminal_->realTerminal(), undo);
				}
			});
		}
		else
		{
			const ElementData source_data_ = real_->terminalData();
			QPointer<TerminalStrip> strip_ptr_ = strip_;
			place_->placeOnce([this, head_, strip_ptr_, source_data_](
					Element *placed, QUndoCommand *undo) {
				m_current_placed = true;
				auto *terminal_ = qobject_cast<TerminalElement *>(placed);
				if (!terminal_ || !strip_ptr_ || !head_
					|| !terminal_->realTerminal()) {
					return;
				}
				TerminalNavigator::applyDataToElement(placed, source_data_);
				new JoinTerminalsCommand(strip_ptr_, head_,
										 {terminal_->realTerminal()}, undo);
			});
		}
		m_current = place_;
		return true;
	}
	return false;
}

void DiagramEventAddTerminals::deleteCurrent()
{
	if (m_current) {
		delete m_current;
		m_current = nullptr;
	}
}

void DiagramEventAddTerminals::afterCurrentEvent()
{
	if (!m_current || m_current->isRunning()) {
		return;
	}
	const bool placed_ = m_current_placed;
	deleteCurrent();
	if (placed_) {
		++m_index;
		if (startCurrent()) {
			return;
		}
	}
	m_running = false;
	emit finish();
}

void DiagramEventAddTerminals::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
	if (!m_current) {
		return;
	}
	m_current->mouseDoubleClickEvent(event);
	afterCurrentEvent();
}

void DiagramEventAddTerminals::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
	if (!m_current) {
		return;
	}
	m_current->mousePressEvent(event);
	afterCurrentEvent();
}

void DiagramEventAddTerminals::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
	if (!m_current) {
		return;
	}
	m_pos = Diagram::snapToGrid(event->scenePos());
	m_current->mouseMoveEvent(event);
	afterCurrentEvent();
}

void DiagramEventAddTerminals::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
	if (!m_current) {
		return;
	}
	m_current->mouseReleaseEvent(event);
	afterCurrentEvent();
}

void DiagramEventAddTerminals::wheelEvent(QGraphicsSceneWheelEvent *event)
{
	if (!m_current) {
		return;
	}
	m_current->wheelEvent(event);
	afterCurrentEvent();
}

void DiagramEventAddTerminals::keyPressEvent(QKeyEvent *event)
{
	if (!m_current) {
		return;
	}
	m_current->keyPressEvent(event);
	afterCurrentEvent();
}

Element *DiagramEventAddTerminals::pendingElement() const
{
	return m_current ? m_current->pendingElement() : nullptr;
}
