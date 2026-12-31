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
#ifndef PLCMANAGERCOMMAND_H
#define PLCMANAGERCOMMAND_H

#include "PlcModel.h"

#include <QPointer>
#include <QUndoCommand>

class QETProject;

/**
	The project's PLC model goes from one state to another in one step of
	the undo stack: the basis of the editing commands of P4.
*/
class PlcManagerCommand : public QUndoCommand
{
	public:
		PlcManagerCommand(QETProject *project, const PlcManager &before,
						  const PlcManager &after,
						  const QString &text = QString(),
						  QUndoCommand *parent = nullptr,
						  bool mergeable = false);
		void undo() override;
		void redo() override;
		int id() const override {return 8;}
		bool mergeWith(const QUndoCommand *other) override;

	private:
		QPointer<QETProject> m_project;
		PlcManager m_before;
		PlcManager m_after;
		bool m_mergeable = false;
};

#endif // PLCMANAGERCOMMAND_H
