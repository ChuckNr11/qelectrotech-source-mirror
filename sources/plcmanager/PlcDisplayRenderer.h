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
#ifndef PLCDISPLAYRENDERER_H
#define PLCDISPLAYRENDERER_H

#include <QDomDocument>
#include <QString>
#include <QUuid>
#include <QVector>

class PlcBoundElement;
class QETProject;

enum class PlcDisplayDirection {
	Input,
	Output,
	Bidirectional
};

enum class PlcDisplaySignalKind {
	Digital,
	Analog
};

/// One channel row of the P0 module-card rendering spike.
struct PlcDisplayChannel
{
	int number = 0;
	PlcDisplayDirection direction = PlcDisplayDirection::Input;
	PlcDisplaySignalKind signalKind = PlcDisplaySignalKind::Digital;
	QString dataType;
	QString address;
	QString tag;
	QString functionText;
	QString comment;
};

/// The data the P0 module-card rendering spike draws.
struct PlcDisplayModule
{
	QString title;
	QString type;
	QString manufacturer;
	QString orderNumber;
	QString position;
	QVector<PlcDisplayChannel> channels;
};

/**
	@brief The PlcDisplayRenderer class
	Turns PLC display data into a regular QElectroTech element definition.
	The P0 implementation draws one module card and creates one real
	terminal per channel. Later template versions refine the same path.
*/
class PlcDisplayRenderer
{
	public:
		static QDomDocument moduleCardDefinition(
				const PlcDisplayModule &module,
				const QUuid &definitionUuid = QUuid());
		static QDomElement exportElmt(
				const PlcDisplayModule &module,
				const QString &filePath,
				const QUuid &definitionUuid = QUuid(),
				QString *errorMessage = nullptr);
		static PlcBoundElement *createBoundModuleCard(
				QETProject *project,
				const PlcDisplayModule &module,
				const QUuid &bindingUuid,
				int *state = nullptr);
};

#endif // PLCDISPLAYRENDERER_H
