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
#ifndef PLCMODEL_H
#define PLCMODEL_H

#include <QDomDocument>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QUuid>

#include <optional>

struct PlcStation;

/**
	One physical connection point of a device or module: a terminal, a
	power contact or a communication port. Terms are grouped by an
	optional connector name (e.g. X80, X1, X3) and a number, with kind
	free text so unknown XML values survive a round trip.
*/
struct PlcTerminal
{
	QUuid uuid;
	QString connector;
	QString number;
	QString name;
	QString kind;
	QString description;
	QString comment;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcTerminal copied() const;
	QString designation() const;
	QString displayText() const;
	bool operator==(const PlcTerminal &other) const;
	bool operator!=(const PlcTerminal &other) const {return !(*this == other);}
};

/**
	One channel of a PLC module. Its address is kept as the raw text and,
	optionally, as the parsed bit offset and length; fields the schema
	does not use stay empty and are not written.
*/
struct PlcChannel
{
	QUuid uuid;
	int number = 0;
	QString io_type;
	QString signal_kind;
	QString data_type;
	QString address;
	std::optional<int> address_offset;
	std::optional<int> address_length;
	QString tag;
	QString function_text;
	QString comment;
	QString scale_min;
	QString scale_max;
	QString scale_offset;
	QString scale_factor;
	QString unit;
	QString status;
	QUuid terminal_uuid;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcChannel copied() const;
	bool operator==(const PlcChannel &other) const;
	bool operator!=(const PlcChannel &other) const {return !(*this == other);}
};

/// A module/card in a device, with its catalog snapshot data.
struct PlcModule
{
	QUuid uuid;
	QString name;
	QString position;
	QString manufacturer;
	QString type;
	QString order_number;
	QString comment;
	QString label;
	QUuid catalog_uuid;
	QUuid catalog_module_uuid;
	std::optional<int> catalog_version;
	QString catalog_name;
	QList<PlcTerminal> terminals;
	QList<PlcChannel> channels;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcModule copied() const;
	QString referenceDesignation(const PlcStation &station) const;
	bool operator==(const PlcModule &other) const;
	bool operator!=(const PlcModule &other) const {return !(*this == other);}
};

/// A CPU, rack, remote I/O station or similar device.
struct PlcDevice
{
	QUuid uuid;
	QString kind;
	QString name;
	QString manufacturer;
	QString type;
	QString order_number;
	QUuid address_owner_uuid;
	QUuid parent_uuid;
	QString comment;
	QString label;
	QList<PlcTerminal> terminals;
	QList<PlcModule> modules;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcDevice copied() const;
	QString effectiveLabel() const;
	QString referenceDesignation(const PlcStation &station) const;
	bool operator==(const PlcDevice &other) const;
	bool operator!=(const PlcDevice &other) const {return !(*this == other);}
};

/// A station / configuration unit.
struct PlcStation
{
	QUuid uuid;
	QString name;
	QString comment;
	QString plant;
	QString location;
	QString higher_plant;
	QString higher_location;
	QList<PlcDevice> devices;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcStation copied() const;
	QString plantPart() const;
	QString locationPart() const;
	QString referenceDesignation(const QString &label) const;
	bool operator==(const PlcStation &other) const;
	bool operator!=(const PlcStation &other) const {return !(*this == other);}
};

/// A placed representation of model objects; it references them by uuid.
struct PlcPlacement
{
	QUuid uuid;
	QUuid model_uuid;
	QUuid template_uuid;
	QString template_id;
	std::optional<int> template_version;
	QUuid folio_uuid;
	std::optional<double> x;
	std::optional<double> y;
	QString role;
	QUuid element_uuid;
	QString visibility;
	QString filter;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcPlacement copied() const;
	bool operator==(const PlcPlacement &other) const;
	bool operator!=(const PlcPlacement &other) const {return !(*this == other);}
};

/// A channel's link to a terminal / terminal strip.
struct PlcTerminalRef
{
	QUuid uuid;
	QUuid channel_uuid;
	QUuid strip_uuid;
	QUuid terminal_uuid;
	QUuid element_uuid;
	QString role;
	QString comment;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcTerminalRef copied() const;
	bool operator==(const PlcTerminalRef &other) const;
	bool operator!=(const PlcTerminalRef &other) const {return !(*this == other);}
};

/// A channel's link to a field device / folio item.
struct PlcTargetRef
{
	QUuid uuid;
	QUuid channel_uuid;
	QUuid target_uuid;
	QString role;
	QString comment;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcTargetRef copied() const;
	bool operator==(const PlcTargetRef &other) const;
	bool operator!=(const PlcTargetRef &other) const {return !(*this == other);}
};

/// The address scheme chosen for a device and its address range.
struct PlcAddressSchemeConfig
{
	QUuid uuid;
	QUuid device_uuid;
	QString scheme_id;
	std::optional<int> scheme_version;
	QString start_address;
	QString end_address;
	QString comment;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcAddressSchemeConfig copied() const;
	bool operator==(const PlcAddressSchemeConfig &other) const;
	bool operator!=(const PlcAddressSchemeConfig &other) const {return !(*this == other);}
};

/**
	The project's new PLC model: the root storing stations, devices,
	modules, channels, associations and display placements. It lives in
	<plc_manager version="1"> and is written only when not empty.
*/
class PlcManager
{
	public:
		int version = 1;
		QList<PlcStation> stations;
		QList<PlcPlacement> placements;
		QList<PlcTerminalRef> terminal_refs;
		QList<PlcTargetRef> target_refs;
		QList<PlcAddressSchemeConfig> address_schemes;
		QMap<QString, QString> unknown_attributes;
		QStringList unknown_children;

		bool isEmpty() const;
		bool operator==(const PlcManager &other) const;
		bool operator!=(const PlcManager &other) const {return !(*this == other);}

			/// The project XML; null when the model is empty
		QDomElement toXml(QDomDocument &document) const;
		static PlcManager fromXml(const QDomElement &manager);
			/// Deep copy with fresh uuids for every copied object and
			/// its references remapped to them
		PlcManager copied() const;

		const PlcStation *station(const QUuid &uuid) const;
		const PlcDevice *device(const QUuid &uuid) const;
		const PlcModule *module(const QUuid &uuid) const;
		const PlcChannel *channel(const QUuid &uuid) const;
		const PlcPlacement *placement(const QUuid &uuid) const;
		const PlcTerminalRef *terminalRef(const QUuid &uuid) const;
		const PlcTargetRef *targetRef(const QUuid &uuid) const;
		const PlcAddressSchemeConfig *addressScheme(const QUuid &uuid) const;
};

#endif // PLCMODEL_H
