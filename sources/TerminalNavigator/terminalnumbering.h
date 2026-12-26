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
#ifndef TERMINALNUMBERING_H
#define TERMINALNUMBERING_H

#include <QSharedPointer>
#include <QString>
#include <QVector>

class QETProject;
class QUndoCommand;
class RealTerminal;
class TerminalStrip;

/**
	@brief The TerminalNumbering namespace
	The numbering rule the terminal navigator offers: a prefix, a first
	number, a step and a number of digits, applied to drawn and reserve
	terminals alike. The preview and the undo command work the same
	numbers out of the same entries.
*/
namespace TerminalNumbering
{
	enum class Order
	{
		PlanX,		///< folio by folio, then left to right
		PlanY,		///< folio by folio, then top to bottom
		StripOrder	///< in the order given (strip, tree selection)
	};

	struct Options
	{
		QString prefix;			///< empty: keep each terminal's prefix
		int start = 1;
		int step = 1;
		int digits = 0;			///< zero padding, 0 = none
		bool also_letters = false;	///< append numbers to letter suffixes
		Order order = Order::PlanX;
	};

	struct Entry
	{
		QSharedPointer<RealTerminal> terminal;
		QString old_label;
		QString new_label;
		bool skipped = false;
		QString reason;
	};

		///Work the entries out: one per terminal (levels only, further
		///drawings are numbered with their level), locked terminals skipped
	QVector<Entry> preview(const QVector<QSharedPointer<RealTerminal>> &targets,
						   const Options &options);
		///Build the undo command changing the labels, null when nothing changes
	QUndoCommand *buildCommand(QETProject *project,
							   const QVector<QSharedPointer<RealTerminal>> &targets,
							   const Options &options,
							   QUndoCommand *parent = nullptr);

		///All terminals of the project: reserve and drawn terminals of
		///the strips and the free drawn terminals of the folios
	QVector<QSharedPointer<RealTerminal>> allTerminals(QETProject *project);
		///The level terminals of one strip
	QVector<QSharedPointer<RealTerminal>> stripTerminals(TerminalStrip *strip);
}

#endif // TERMINALNUMBERING_H
