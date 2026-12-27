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
#ifndef PLCDISPLAYRENDERER_H
#define PLCDISPLAYRENDERER_H

#include "PlcDisplayTemplate.h"
#include "PlcModel.h"

#include <QDomDocument>
#include <QList>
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

/// One channel row of a PLC display.
struct PlcDisplayChannel
{
	QUuid channel_uuid;
	QUuid terminal_uuid;
	int number = 0;
	PlcDisplayDirection direction = PlcDisplayDirection::Input;
	PlcDisplaySignalKind signalKind = PlcDisplaySignalKind::Digital;
	QString dataType;
	QString address;
	QString tag;
	QString functionText;
	QString comment;
};

/**
	The data one display renders for a module, including its station/device
	context and its physical terminals. It can be filled directly or from
	the project model with PlcDisplayRenderer::fromModel().
*/
struct PlcDisplayModule
{
	QUuid module_uuid;
	QString title;
	QString type;
	QString manufacturer;
	QString orderNumber;
	QString position;
	QString stationName;
	QString stationPlant;
	QString stationLocation;
	QString deviceKind;
	QString deviceName;
	QString deviceLabel;
	QString deviceType;
	QString deviceOrderNumber;
	QUuid focus_channel_uuid;
	QVector<PlcDisplayChannel> channels;
	QList<PlcTerminal> terminals;
};

/**
	A device/rack context for overview and summary templates: station and
	device fields plus all display modules of the device.
*/
struct PlcDisplayRack
{
	QString stationName;
	QString stationPlant;
	QString stationLocation;
	QString deviceKind;
	QString deviceName;
	QString deviceLabel;
	QString deviceType;
	QString deviceOrderNumber;
	int device_count = 1;
	QList<PlcTerminal> deviceTerminals;
	QList<PlcDisplayModule> modules;
};

/**
	@brief The PlcDisplayRenderer class
	Turns PLC model/display data and a declarative PlcDisplayTemplate into
	regular QElectroTech element definitions. The template supplies layout
	parameters and placeholder bindings; terminals are real QET terminals
	with stable UUIDs derived from model terminal UUIDs.
*/
class PlcDisplayRenderer
{
	public:
		static PlcDisplayModule fromModel(const PlcStation &station,
										  const PlcDevice &device,
										  const PlcModule &module);
		static PlcDisplayRack rackFromModel(const PlcStation &station,
											const PlcDevice &device);

		static QDomDocument moduleCardDefinition(
				const PlcDisplayModule &module,
				const QUuid &definitionUuid = QUuid());
		static QDomDocument moduleCardDefinition(
				const PlcDisplayModule &module,
				const PlcDisplayTemplate &display_template,
				const QUuid &definitionUuid = QUuid());
		static QDomDocument definition(
				const PlcDisplayTemplate &display_template,
				const PlcDisplayModule &module,
				const QUuid &definitionUuid = QUuid());
		static QDomDocument rackOverviewDefinition(
				const PlcDisplayTemplate &display_template,
				const PlcDisplayRack &rack,
				const QUuid &definitionUuid = QUuid());
		static QDomDocument summaryDefinition(
				const PlcDisplayTemplate &display_template,
				const PlcDisplayRack &rack,
				const QUuid &definitionUuid = QUuid());

		/// Build the definition for @p model_uuid (station, device, module or
		/// channel) with the display kind @p kind. Returns a null document
		/// when the model object does not match the display kind.
		static QDomDocument definitionForModel(
				const PlcManager &manager,
				const QUuid &model_uuid,
				const QString &kind,
				const PlcDisplayTemplate &display_template,
				const QUuid &definitionUuid = QUuid());

		static QDomElement exportElmt(
				const PlcDisplayModule &module,
				const QString &filePath,
				const QUuid &definitionUuid = QUuid(),
				QString *errorMessage = nullptr);
		static QDomElement exportModelElmt(
				const PlcManager &manager,
				const QUuid &model_uuid,
				const QString &kind,
				const PlcDisplayTemplate &display_template,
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
