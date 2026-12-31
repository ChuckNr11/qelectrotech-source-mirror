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
#ifndef PLCAMLIMPORT_H
#define PLCAMLIMPORT_H

#include "PlcIoImport.h"

#include <QByteArray>
#include <QString>

/**
	Reads AutomationML AR APC project data (`.aml` or `.amlx`) and turns
	its InstanceHierarchy into the common PLC table rows. The rows can then
	be mapped, previewed and applied through the P8 import pipeline.
*/
class PlcAmlImport
{
	public:
		static bool readFile(const QString &path, PlcTableData *data,
							 QString *error = nullptr);
		static bool readXml(const QByteArray &xml, const QString &source_name,
							PlcTableData *data, QString *error = nullptr);
};

#endif // PLCAMLIMPORT_H
