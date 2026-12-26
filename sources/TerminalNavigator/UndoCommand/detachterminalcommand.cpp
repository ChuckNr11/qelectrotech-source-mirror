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
#include <QObject>
#include "detachterminalcommand.h"
#include <TerminalNavigator/terminalnavigator.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>

DetachTerminalCommand::DetachTerminalCommand(TerminalStrip *strip,
											 const QSharedPointer<PhysicalTerminal> &block,
											 QUndoCommand *parent) :
	QUndoCommand(parent),
	m_strip(strip),
	m_block(block)
{
	QList<Element *> elements_;
	if (block)
	{
		for (const auto &real_ : block->realTerminals())
		{
			if (!real_) {
				continue;
			}
			if (real_->element()) {
				auto spare_ = RealTerminal::createSpare(real_->terminalData());
				m_levels.append({real_, spare_});
				elements_ << real_->element();
			}
		}
		m_joined = block->joinedDrawings();
		for (const auto &joined_ : std::as_const(m_joined)) {
			if (joined_.drawing && joined_.drawing->element()) {
				elements_ << joined_.drawing->element();
			}
		}
		TerminalNavigator::deleteElementCommands(elements_, this);
	}
	setText(QObject::tr("Delete the terminal from the drawing"));
}

void DetachTerminalCommand::redo()
{
	if (m_strip && m_block)
	{
		if (!m_joined.isEmpty()) {
			m_block->setJoinedDrawings({});
		}
		for (const auto &level_ : std::as_const(m_levels)) {
			m_strip->replaceRealTerminal(level_.drawn, level_.spare);
		}
	}
		//The delete commands of the drawings, one per folio
	QUndoCommand::redo();
}

void DetachTerminalCommand::undo()
{
		//Put the symbols back first: the terminals become drawn again
	QUndoCommand::undo();

	if (m_strip && m_block)
	{
		for (int i = m_levels.size() - 1 ; i >= 0 ; --i) {
			const auto &level_ = m_levels.at(i);
			m_strip->replaceRealTerminal(level_.spare, level_.drawn);
		}
		if (!m_joined.isEmpty()) {
			m_block->setJoinedDrawings(m_joined);
		}
	}
}

DetachDrawingCommand::DetachDrawingCommand(
		TerminalStrip *strip,
		const QSharedPointer<RealTerminal> &drawn,
		QUndoCommand *parent) :
	QUndoCommand(parent),
	m_strip(strip),
	m_drawn(drawn)
{
	QList<Element *> elements_;
	if (strip && drawn && !drawn->isSpare() && drawn->element()) {
		m_spare = RealTerminal::createSpare(drawn->terminalData());
		elements_ << drawn->element();
		TerminalNavigator::deleteElementCommands(elements_, this);
	}
	setText(QObject::tr("Delete the terminal from the drawing"));
}

void DetachDrawingCommand::redo()
{
	if (m_strip && m_drawn && m_spare) {
		m_strip->replaceRealTerminal(m_drawn, m_spare);
	}
	QUndoCommand::redo();
}

void DetachDrawingCommand::undo()
{
	QUndoCommand::undo();
	if (m_strip && m_drawn && m_spare) {
		m_strip->replaceRealTerminal(m_spare, m_drawn);
	}
}
