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
#ifndef PLCCHECKS_H
#define PLCCHECKS_H

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUuid>

class QETProject;

/**
	Checks of the new PLC model. They are read only and return findings
	with stable object UUIDs; ProjectCheck exposes them in its Check panel
	and CheckFixes corrects the unambiguous ones.
*/
class PlcChecks
{
	Q_DECLARE_TR_FUNCTIONS(PlcChecks)

	public:
		enum class Kind {
			DuplicateAddress,
			DuplicateTag,
			InvalidAddress,
			InvalidTag,
			DataTypeMismatch,
			Structure,
			Placements,
			Modules,
			UnusedChannels,
			References
		};

		struct Place
		{
			QUuid element_uuid;
			QUuid folio_uuid;
			QString text;
		};

		struct Finding
		{
			Kind kind = Kind::DuplicateAddress;
			QString text;
			QString detail;
			QStringList ids;
			QList<Place> places;
		};

		struct Result
		{
			QList<Finding> findings;
			QStringList unchecked;
		};

		static QList<Kind> kinds();
		static QString id(Kind kind);
		static QString title(Kind kind);
		static QString toolTip(Kind kind);
		static bool offByDefault(Kind kind);
		static Result run(QETProject *project, Kind kind);

			/// The address scheme configured for the CPU owner of @p channel_uuid,
			/// or the default scheme when none is configured.
		static QString schemeId(QETProject *project, const QUuid &channel_uuid);
		static QString channelLabel(QETProject *project, const QUuid &channel_uuid);
};

#endif // PLCCHECKS_H
