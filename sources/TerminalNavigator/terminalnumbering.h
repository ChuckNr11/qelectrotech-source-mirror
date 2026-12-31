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

#include <QHash>
#include <QSharedPointer>
#include <QString>
#include <QVector>

class Element;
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

		///One label used more than once in a terminal group
	struct LabelConflict
	{
		TerminalStrip *strip = nullptr;
		QString label;
	};

		///The terminal strip of @a project at @a installation, @a location
		///named @a group_name, or nullptr
	TerminalStrip *stripForPlace(QETProject *project,
								 const QString &installation,
								 const QString &location,
								 const QString &group_name);
		///The smallest number not used by a label starting with @a prefix
		///in the terminal group at the given place (1 when none exists)
	int nextFreeNumber(QETProject *project,
					   const QString &installation,
					   const QString &location,
					   const QString &group_name,
					   const QString &prefix);
		///@a prefix followed by the next free number of @a strip
	QString suggestedFreeLabel(TerminalStrip *strip, const QString &prefix);
		///Labels used more than once in @a strip; @a proposed holds the
		///effective labels of terminals whose label would change
	QVector<LabelConflict> duplicateLabels(
			TerminalStrip *strip,
			const QHash<RealTerminal *, QString> &proposed = {});
		///The same over every terminal group of @a project
	QVector<LabelConflict> duplicateLabels(
			QETProject *project,
			const QHash<RealTerminal *, QString> &proposed = {});

		///Duplicate labels which would arise from proposed new labels of
		///terminal elements (keyed by element). Only terminals belonging
		///to a strip are considered. When @a suggestion is given it
		///receives a free label for the first conflict, if one exists.
	QVector<LabelConflict> duplicateLabelsForElementChanges(
			const QHash<Element *, QString> &proposed_element_labels,
			QString *suggestion = nullptr);
		///A short user-facing text naming @a conflicts and @a suggestion
	QString duplicateLabelMessage(
			const QVector<LabelConflict> &conflicts,
			const QString &suggestion = QString());
}

#endif // TERMINALNUMBERING_H
