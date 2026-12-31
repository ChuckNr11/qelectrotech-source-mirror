// SPDX-License-Identifier: GPL-2.0-or-later
/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#ifndef PLCMARSHALLING_H
#define PLCMARSHALLING_H

#include "PlcModel.h"

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QUuid>

class QETProject;

/// One terminal of a project terminal strip that a channel can be assigned to.
struct PlcExternalTerminal
{
	QUuid strip_uuid;
	QString strip_name;
	QUuid terminal_uuid;
	QUuid element_uuid;
	QString label;
	QString xref;
	bool spare = false;

	QString displayText() const;
};

/**
	Assigns PLC channels to external terminals/terminal strips (marshalling).
	Every change is one PlcManagerCommand on the project undo stack.
*/
class PlcMarshalling
{
	Q_DECLARE_TR_FUNCTIONS(PlcMarshalling)

	public:
		static QList<PlcExternalTerminal> availableTerminals(QETProject *project);
		static QList<PlcTerminalRef> refsForChannel(QETProject *project,
													const QUuid &channel_uuid);
		static QUuid addRef(QETProject *project, PlcTerminalRef ref,
							QString *error = nullptr);
		static bool updateRef(QETProject *project, const PlcTerminalRef &ref,
							  QString *error = nullptr);
		static bool removeRef(QETProject *project, const QUuid &ref_uuid,
							  QString *error = nullptr);
		static QString channelLabel(QETProject *project, const QUuid &channel_uuid);
};

#endif // PLCMARSHALLING_H
