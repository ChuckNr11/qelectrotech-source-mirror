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
#ifndef PLCEDITSERVICE_H
#define PLCEDITSERVICE_H

#include "PlcAddressing.h"
#include "PlcCatalog.h"
#include "PlcDisplayTemplate.h"
#include "PlcModel.h"

#include <QCoreApplication>
#include <QList>
#include <QPointF>
#include <QString>
#include <QUuid>

class Diagram;
class QETProject;

struct PlcAddressProposal
{
	QUuid channel_uuid;
	QString address;
	int address_offset = 0;
	int address_length = 0;
};

struct PlcTagProposal
{
	QUuid channel_uuid;
	QString current_tag;
	QString proposed_tag;
};

/**
	Model editing for the PLC Navigator. Every operation changes a copy of
	the project's PLC model and pushes one descriptive PlcManagerCommand on
	the project undo stack: one user edit is one undo step. Deletions leave
	placements in the model as orphans for later reporting.
*/
class PlcEditService
{
	Q_DECLARE_TR_FUNCTIONS(PlcEditService)

	public:
		/// MIME type used to drag a PLC model object onto a folio.
		static constexpr const char *ModelMimeType =
				"application/x-qet-plc-model-uuid";
		static QUuid addStation(QETProject *project, const PlcStation &station,
								int index = -1);
		static QUuid addDevice(QETProject *project, const QUuid &station_uuid,
							   const PlcDevice &device, int index = -1);
		static QUuid addDeviceFromCatalog(QETProject *project,
										  const QUuid &station_uuid,
										  const PlcCatalog &catalog,
										  const QUuid &catalog_device_uuid,
										  int index = -1);
		static QUuid addModule(QETProject *project, const QUuid &device_uuid,
							   const PlcModule &module, int index = -1);
		static QUuid addChannel(QETProject *project, const QUuid &module_uuid,
								const PlcChannel &channel, int index = -1);
		static QUuid addModuleFromCatalog(QETProject *project,
										  const QUuid &device_uuid,
										  const PlcCatalog &catalog,
										  const QUuid &catalog_module_uuid,
										  int index = -1);

		static bool editStation(QETProject *project, const PlcStation &station);
		static bool editDevice(QETProject *project, const PlcDevice &device);
		static bool editModule(QETProject *project, const PlcModule &module);
		static bool editChannel(QETProject *project, const PlcChannel &channel);
		static bool editChannels(QETProject *project,
								 const QList<PlcChannel> &channels,
								 const QString &text = QString());

		static bool removeStation(QETProject *project, const QUuid &uuid);
		static bool removeDevice(QETProject *project, const QUuid &uuid);
		static bool removeModule(QETProject *project, const QUuid &uuid);
		static bool removeChannel(QETProject *project, const QUuid &uuid);
		static bool removeChannels(QETProject *project, const QList<QUuid> &uuids,
								   const QString &text = QString());

		static QUuid duplicateStation(QETProject *project, const QUuid &uuid,
									  int index = -1);
		static QUuid duplicateDevice(QETProject *project, const QUuid &uuid,
									 int index = -1);
		static QUuid duplicateModule(QETProject *project, const QUuid &uuid,
									 int index = -1);
		static QUuid duplicateChannel(QETProject *project, const QUuid &uuid,
									  int index = -1);

		static bool moveStation(QETProject *project, const QUuid &uuid, int index);
		static bool moveDevice(QETProject *project, const QUuid &uuid,
							   const QUuid &target_station_uuid, int index = -1);
		static bool moveModule(QETProject *project, const QUuid &uuid,
							   const QUuid &target_device_uuid, int index = -1);
		static bool moveChannel(QETProject *project, const QUuid &uuid,
								const QUuid &target_module_uuid, int index = -1);
		static bool moveStationBy(QETProject *project, const QUuid &uuid, int delta);
		static bool moveDeviceBy(QETProject *project, const QUuid &uuid, int delta);
		static bool moveModuleBy(QETProject *project, const QUuid &uuid, int delta);
		static bool moveChannelBy(QETProject *project, const QUuid &uuid, int delta);

		/// Create a bound display element on @p folio and its PlcPlacement.
		static QUuid placeDisplay(QETProject *project, const QUuid &model_uuid,
								  const PlcDisplayTemplate &display_template,
								  Diagram *folio, const QPointF &position,
								  QString *error = nullptr);
		static bool removePlacement(QETProject *project, const QUuid &placement_uuid);
		static bool movePlacement(QETProject *project, const QUuid &placement_uuid,
								  const QPointF &position);

		/// Place the given channels of one module in a grid as one undo step.
		static QList<QUuid> placeChannelSequence(
				QETProject *project, const QUuid &module_uuid,
				const QList<QUuid> &channel_uuids,
				const PlcDisplayTemplate &display_template,
				Diagram *folio, const QPointF &start,
				int columns, const QPointF &spacing,
				QString *error = nullptr);

		/// Preview automatic address assignments for the given channels
		/// (empty list: all channels) without changing the project.
		static QList<PlcAddressProposal> previewAutoAddress(
				QETProject *project, const QList<QUuid> &channel_uuids,
				bool only_empty, PlcAddressAllocationMode mode,
				QString *error = nullptr,
				const QString &scheme_override = QString());
		/// Apply the previewed address assignments as one undo step.
		static bool autoAddressChannels(
				QETProject *project, const QList<QUuid> &channel_uuids,
				bool only_empty, PlcAddressAllocationMode mode,
				QString *error = nullptr,
				const QString &scheme_override = QString());

		/// Preview tag suggestions from function text for the given channels.
		static QList<PlcTagProposal> previewTags(
				QETProject *project, const QList<QUuid> &channel_uuids,
				bool overwrite_existing, QString *error = nullptr);
		/// Apply the tag suggestions as one undo step.
		static bool generateTags(
				QETProject *project, const QList<QUuid> &channel_uuids,
				bool overwrite_existing, QString *error = nullptr);
		/// Apply address and tag suggestions together as one undo step.
		static bool applyAddressing(
				QETProject *project, const QList<QUuid> &channel_uuids,
				bool only_empty, PlcAddressAllocationMode mode,
				bool generate_tags, QString *error = nullptr,
				const QString &scheme_override = QString());
};

#endif // PLCEDITSERVICE_H
