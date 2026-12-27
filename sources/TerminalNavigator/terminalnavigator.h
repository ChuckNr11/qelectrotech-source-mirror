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
#ifndef TERMINALNAVIGATOR_H
#define TERMINALNAVIGATOR_H

#include <QList>
#include <QPointF>
#include <QSharedPointer>
#include <QString>
#include <QVector>

class Diagram;
class Element;
class ElementsLocation;
class PhysicalTerminal;
class QETProject;
class QMimeData;
class QUndoCommand;
class RealTerminal;
class TerminalStrip;
class ElementData;
class QWidget;

/**
	@brief The TerminalNavigator namespace
	Data helpers shared by the terminal navigator dock, its dialogs and
	their undo commands. Nothing here stores data of its own: everything
	is read from the project and written back through undo commands.
*/
namespace TerminalNavigator
{
		///Mime type of terminals dragged from the navigator to a folio
	QString mimeType();
	QMimeData *mimeDataForUuids(const QVector<QUuid> &uuids);
	QVector<QUuid> uuidsFromMimeData(const QMimeData *mime_data);
		///Human readable mime type of the navigator
	QString mimeTypeName();

		///Find a real terminal of any strip of @a project (levels and
		///further drawings), null when there is none with @a uuid
	QSharedPointer<RealTerminal> realTerminalForUuid(QETProject *project,
													 const QUuid &uuid);
		///Find the symbol of a free terminal with @a uuid
	Element *freeTerminalElementForUuid(QETProject *project, const QUuid &uuid);

		///All symbols (levels and further drawings) drawing @a block
	QVector<Element *> drawingsOf(const QSharedPointer<PhysicalTerminal> &block);
		///True when at least one level of @a block is drawn on a folio
	bool hasDrawing(const QSharedPointer<PhysicalTerminal> &block);

		///Ensure the project's embedded collection has the default terminal
		///symbol the navigator places terminals with
	ElementsLocation ensureTerminalSymbol(QETProject *project);
		///True when @a location names a terminal element (link_type terminal)
	bool isTerminalElementLocation(const ElementsLocation &location);
		///Collection path the user chose for all projects, empty if none
	QString globalTerminalElementPath();
		///Set or clear the collection path used as global default
	void setGlobalTerminalElementPath(const QString &path);
		///The element the navigator places for terminals in @a project:
		///project choice, then global default, then the built-in symbol
	ElementsLocation terminalSymbolFor(QETProject *project);
		///Every distinct terminal element symbol used by a placed terminal
		///of @a project, plus the symbol terminalSymbolFor() returns, sorted
		///by name
	QVector<ElementsLocation> terminalElementsInProject(QETProject *project);
		///Let the user choose a terminal element for @a project and ask
		///whether it is only for this project or also the global default.
		///True when the project symbol was set.
	bool chooseTerminalElement(QETProject *project, QWidget *parent = nullptr);

		///Rename the installation of every terminal strip of @a project
		///whose installation is @a old_name, as one undoable step
	void renameInstallation(QETProject *project, const QString &old_name,
							const QString &new_name);
		///Rename the location of every terminal strip of @a project under
		///@a installation whose location is @a old_name, as one undoable step
	void renameLocation(QETProject *project, const QString &installation,
						const QString &old_name, const QString &new_name);

		///Start the interactive placement of the terminals with \a uuids
		///on \a diagram at \a pos, one after another: a reserve terminal
		///is placed with its data, a drawn terminal gets another drawing
		///joined to it
	bool startTerminalPlacement(Diagram *diagram, const QVector<QUuid> &uuids,
								const QPointF &pos);

		///Activate the folio of \a element, select it and center the view
	void showElementOnFolio(Element *element);

		///True when \a diagram has a non-empty installation or location
		///that differs from the one of \a strip. When \a message is given
		///it receives the text for the question dialog.
	bool sheetDiffersFromStrip(Diagram *diagram, TerminalStrip *strip,
							   QString *message = nullptr);

		///Copy the terminal data of \a data onto the element \a element
		///without touching what the symbol itself draws
	void applyDataToElement(Element *element, const ElementData &data);

		///Build delete commands for \a elements, one per folio, as
		///children of \a parent. The terminal strip side is left to the
		///caller (no terminal is taken out of a strip by these commands)
	QList<QUndoCommand *> deleteElementCommands(const QList<Element *> &elements,
												QUndoCommand *parent);
}

#endif // TERMINALNAVIGATOR_H
