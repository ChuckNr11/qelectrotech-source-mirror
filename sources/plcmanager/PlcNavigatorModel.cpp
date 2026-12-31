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
#include "PlcNavigatorModel.h"

#include "PlcAddressing.h"

#include <QCoreApplication>
#include <QSettings>

namespace {

bool equalsIgnoreCase(const QString &value, const QString &expected)
{
	return value.compare(expected, Qt::CaseInsensitive) == 0;
}

QString terminalSummary(const QList<PlcTerminal> &terminals)
{
	QStringList parts;
	for (const PlcTerminal &terminal : terminals)
		parts << terminal.displayText();
	return parts.join(QStringLiteral(", "));
}

bool matchesFilter(const PlcNavigatorChannelInfo &info, PlcNavigatorFilter filter)
{
	const PlcChannel &channel = info.channel;
	switch (filter) {
		case PlcNavigatorFilter::All:
			return true;
		case PlcNavigatorFilter::Inputs:
			return equalsIgnoreCase(channel.io_type, QStringLiteral("input"));
		case PlcNavigatorFilter::Outputs:
			return equalsIgnoreCase(channel.io_type, QStringLiteral("output"));
		case PlcNavigatorFilter::Analog:
			return equalsIgnoreCase(channel.signal_kind, QStringLiteral("analog"));
		case PlcNavigatorFilter::Digital:
			return equalsIgnoreCase(channel.signal_kind, QStringLiteral("digital"));
		case PlcNavigatorFilter::Unaddressed:
			return channel.address.trimmed().isEmpty();
		case PlcNavigatorFilter::WithIssues:
			return info.hasIssues();
	}
	return true;
}

} // namespace

PlcNavigatorQuery::PlcNavigatorQuery(const PlcManager &manager)
{
	QHash<QString, int> address_counts;
	QHash<QString, int> tag_counts;
	QHash<QString, QSet<QUuid>> tag_owners;
	const bool tags_per_owner =
			PlcAddressing::tagScope() == PlcTagScope::AddressOwner;
	struct RawChannel {
		QUuid station_uuid, device_uuid, owner_uuid, module_uuid;
		QString station_name, device_name, module_name, module_position;
		QString station_plant, station_location;
		QString station_higher_plant, station_higher_location;
		QString device_label, module_label;
		QString terminal_text;
		const PlcChannel *channel;
		QString search_text;
	};
	QList<RawChannel> raw_channels;

	for (const PlcStation &station : manager.stations) {
		m_model_uuids.insert(station.uuid);
		for (const PlcDevice &device : station.devices) {
			m_model_uuids.insert(device.uuid);
			const QUuid owner_uuid =
					PlcAddressing::addressOwnerUuid(manager, device);
			for (const PlcModule &module : device.modules) {
				m_model_uuids.insert(module.uuid);
				for (const PlcChannel &channel : module.channels) {
					m_model_uuids.insert(channel.uuid);
					QString terminal_text;
					for (const PlcTerminal &terminal : module.terminals) {
						if (terminal.uuid == channel.terminal_uuid) {
							terminal_text = terminal.displayText();
							break;
						}
					}
					const QString search_text = [&]() {
						QStringList fields{
							station.name, station.comment, station.plant,
							station.location, station.higher_plant,
							station.higher_location, device.kind, device.name,
							device.label, device.manufacturer, device.type,
							device.order_number, device.comment, module.name,
							module.label, module.position, module.manufacturer,
							module.type, module.order_number, module.comment,
							module.catalog_name, terminal_text,
							channel.tag, channel.address,
							channel.io_type, channel.signal_kind,
							channel.data_type, channel.function_text,
							channel.comment, channel.unit, channel.status,
							QString::number(channel.number), channel.scale_min,
							channel.scale_max, channel.scale_offset,
							channel.scale_factor};
						return fields.join(QLatin1Char('\n'));
					}();
					raw_channels.append({
						station.uuid, device.uuid, owner_uuid, module.uuid,
						station.name, device.name, module.name, module.position,
						station.plant, station.location, station.higher_plant,
						station.higher_location, device.label, module.label,
						terminal_text, &channel, search_text});
					const QString address = channel.address.trimmed();
					if (!address.isEmpty())
						++address_counts[address];
					const QString tag = channel.tag.trimmed();
					if (!tag.isEmpty()) {
						tag_owners[tag].insert(owner_uuid);
						const QString key = tags_per_owner
								? owner_uuid.toString() + QLatin1Char('\n') + tag
								: tag;
						++tag_counts[key];
					}
				}
			}
		}
	}

	for (const RawChannel &raw : raw_channels) {
		PlcNavigatorChannelInfo info;
		info.station_uuid = raw.station_uuid;
		info.device_uuid = raw.device_uuid;
		info.module_uuid = raw.module_uuid;
		info.channel_uuid = raw.channel->uuid;
		info.station_name = raw.station_name;
		info.device_name = raw.device_name;
		info.module_name = raw.module_name;
		info.module_position = raw.module_position;
		info.station_plant = raw.station_plant;
		info.station_location = raw.station_location;
		info.station_higher_plant = raw.station_higher_plant;
		info.station_higher_location = raw.station_higher_location;
		info.device_label = raw.device_label;
		info.module_label = raw.module_label;
		info.terminal = raw.terminal_text;
		info.channel = *raw.channel;
		info.search_text = raw.search_text;

		const auto add_issue = [this, &info](PlcNavigatorIssueKind kind,
											 const QString &detail) {
			info.issue_kinds.insert(kind);
			PlcNavigatorIssue issue;
			issue.kind = kind;
			issue.object_uuid = info.channel_uuid;
			issue.channel_number = info.channel.number;
			issue.detail = detail;
			m_issues.append(issue);
		};
		const QString address = raw.channel->address.trimmed();
		const QString tag = raw.channel->tag.trimmed();
		if (address.isEmpty())
			add_issue(PlcNavigatorIssueKind::MissingAddress, QString());
		else if (address_counts.value(address) > 1)
			add_issue(PlcNavigatorIssueKind::DuplicateAddress, address);
		if (tag.isEmpty()) {
			add_issue(PlcNavigatorIssueKind::MissingTag, QString());
		} else {
			const QString key = tags_per_owner
					? raw.owner_uuid.toString() + QLatin1Char('\n') + tag : tag;
			if (tag_counts.value(key) > 1)
				add_issue(PlcNavigatorIssueKind::DuplicateTag, tag);
			else if (tags_per_owner && tag_owners.value(tag).size() > 1)
				add_issue(PlcNavigatorIssueKind::DuplicateTagOtherOwner, tag);
		}
		if (!info.issue_kinds.isEmpty())
			m_channel_issues.insert(info.channel_uuid, info.issue_kinds);
		m_channels.append(info);
	}

	for (const PlcPlacement &placement : manager.placements) {
		if (!placement.model_uuid.isNull()
				&& m_model_uuids.contains(placement.model_uuid))
			continue;
		++m_orphan_placements;
		PlcNavigatorIssue issue;
		issue.kind = PlcNavigatorIssueKind::OrphanPlacement;
		issue.object_uuid = placement.uuid;
		issue.related_uuid = placement.model_uuid;
		issue.detail = placement.model_uuid.isNull()
				? QString() : placement.model_uuid.toString();
		m_issues.append(issue);
	}
}

QList<PlcNavigatorChannelInfo> PlcNavigatorQuery::channels(
		PlcNavigatorFilter filter, const QString &search,
		const QUuid &scope_uuid) const
{
	const QString needle = search.trimmed();
	QList<PlcNavigatorChannelInfo> result;
	for (const PlcNavigatorChannelInfo &info : m_channels) {
		if (!scope_uuid.isNull()
				&& info.station_uuid != scope_uuid
				&& info.device_uuid != scope_uuid
				&& info.module_uuid != scope_uuid
				&& info.channel_uuid != scope_uuid)
			continue;
		if (!matchesFilter(info, filter))
			continue;
		if (!needle.isEmpty()
				&& !info.search_text.contains(needle, Qt::CaseInsensitive))
			continue;
		result.append(info);
	}
	return result;
}

QSet<PlcNavigatorIssueKind> PlcNavigatorQuery::issuesForChannel(
		const QUuid &channel_uuid) const
{
	return m_channel_issues.value(channel_uuid);
}

namespace {

QString nodeKey(PlcTreeNodeKind kind)
{
	switch (kind) {
		case PlcTreeNodeKind::Station:
			return QStringLiteral("station");
		case PlcTreeNodeKind::Device:
			return QStringLiteral("device");
		case PlcTreeNodeKind::Module:
			return QStringLiteral("module");
		case PlcTreeNodeKind::Channel:
			return QStringLiteral("channel");
	}
	return QString();
}

bool isValidField(PlcTreeNodeKind kind, PlcTreeField field)
{
	return PlcTreeColumnConfig::availableFields(kind).contains(field);
}

} // namespace

PlcTreeColumnConfig PlcTreeColumnConfig::defaults()
{
	PlcTreeColumnConfig config;
	config.structure[int(PlcTreeNodeKind::Station)] = {PlcTreeField::Name};
	config.details[int(PlcTreeNodeKind::Station)] = {
		PlcTreeField::Plant, PlcTreeField::Location};
	config.structure[int(PlcTreeNodeKind::Device)] = {PlcTreeField::Label};
	config.details[int(PlcTreeNodeKind::Device)] = {
		PlcTreeField::Name, PlcTreeField::Type, PlcTreeField::OrderNumber};
	config.structure[int(PlcTreeNodeKind::Module)] = {PlcTreeField::Name};
	config.details[int(PlcTreeNodeKind::Module)] = {
		PlcTreeField::Position, PlcTreeField::Type, PlcTreeField::OrderNumber};
	config.structure[int(PlcTreeNodeKind::Channel)] = {PlcTreeField::Address};
	config.details[int(PlcTreeNodeKind::Channel)] = {
		PlcTreeField::Tag, PlcTreeField::Function};
	return config;
}

PlcTreeColumnConfig PlcTreeColumnConfig::load()
{
	PlcTreeColumnConfig config = defaults();
	QSettings settings;
	for (const PlcTreeNodeKind kind : {
			 PlcTreeNodeKind::Station, PlcTreeNodeKind::Device,
			 PlcTreeNodeKind::Module, PlcTreeNodeKind::Channel}) {
		const QString base = QStringLiteral("plc_navigator/tree_columns/%1/")
				.arg(nodeKey(kind));
		for (const bool is_details : {false, true}) {
			const QString key = base
					+ (is_details ? QStringLiteral("details")
								  : QStringLiteral("structure"));
			if (!settings.contains(key)) continue;
			QList<PlcTreeField> fields;
			for (const QVariant &value : settings.value(key).toList()) {
				const int raw = value.toInt();
				if (raw < 0) continue;
				const auto field = static_cast<PlcTreeField>(raw);
				if (isValidField(kind, field))
					fields.append(field);
			}
			config.fieldsRef(kind, is_details) = fields;
		}
	}
	return config;
}

void PlcTreeColumnConfig::save() const
{
	QSettings settings;
	for (const PlcTreeNodeKind kind : {
			 PlcTreeNodeKind::Station, PlcTreeNodeKind::Device,
			 PlcTreeNodeKind::Module, PlcTreeNodeKind::Channel}) {
		const QString base = QStringLiteral("plc_navigator/tree_columns/%1/")
				.arg(nodeKey(kind));
		for (const bool is_details : {false, true}) {
			QVariantList values;
			for (const PlcTreeField field : fields(kind, is_details))
				values << int(field);
			settings.setValue(base
							  + (is_details ? QStringLiteral("details")
											: QStringLiteral("structure")),
							  values);
		}
	}
	settings.sync();
}

const QList<PlcTreeField> &PlcTreeColumnConfig::fields(
		PlcTreeNodeKind kind, bool is_details) const
{
	return is_details ? details[int(kind)] : structure[int(kind)];
}

QList<PlcTreeField> &PlcTreeColumnConfig::fieldsRef(
		PlcTreeNodeKind kind, bool is_details)
{
	return is_details ? details[int(kind)] : structure[int(kind)];
}

QList<PlcTreeField> PlcTreeColumnConfig::availableFields(PlcTreeNodeKind kind)
{
	switch (kind) {
		case PlcTreeNodeKind::Station:
			return {PlcTreeField::Name, PlcTreeField::Plant,
					PlcTreeField::Location, PlcTreeField::HigherPlant,
					PlcTreeField::HigherLocation, PlcTreeField::Comment};
		case PlcTreeNodeKind::Device:
			return {PlcTreeField::Name, PlcTreeField::Label,
					PlcTreeField::ReferenceDesignation, PlcTreeField::Plant,
					PlcTreeField::Location, PlcTreeField::Kind,
					PlcTreeField::Manufacturer, PlcTreeField::Type,
					PlcTreeField::OrderNumber, PlcTreeField::Comment,
					PlcTreeField::Terminals};
		case PlcTreeNodeKind::Module:
			return {PlcTreeField::Name, PlcTreeField::Label,
					PlcTreeField::ReferenceDesignation, PlcTreeField::Position,
					PlcTreeField::Plant, PlcTreeField::Location,
					PlcTreeField::Manufacturer, PlcTreeField::Type,
					PlcTreeField::OrderNumber, PlcTreeField::Catalog,
					PlcTreeField::Comment, PlcTreeField::Terminals};
		case PlcTreeNodeKind::Channel:
			return {PlcTreeField::Address, PlcTreeField::Tag,
					PlcTreeField::Function, PlcTreeField::Direction,
					PlcTreeField::SignalKind, PlcTreeField::DataType,
					PlcTreeField::Number, PlcTreeField::Module,
					PlcTreeField::Device, PlcTreeField::Station,
					PlcTreeField::Comment, PlcTreeField::Status,
					PlcTreeField::Terminal};
	}
	return {};
}

QString PlcTreeColumnConfig::fieldLabel(PlcTreeField field)
{
	const auto tr = [](const char *text) {
		return QCoreApplication::translate("PlcTreeColumns", text);
	};
	switch (field) {
		case PlcTreeField::Name: return tr("Name");
		case PlcTreeField::Label: return tr("Label (BMK)");
		case PlcTreeField::Plant: return tr("Plant");
		case PlcTreeField::Location: return tr("Location");
		case PlcTreeField::HigherPlant: return tr("Higher plant");
		case PlcTreeField::HigherLocation: return tr("Higher location");
		case PlcTreeField::ReferenceDesignation:
			return tr("Reference designation");
		case PlcTreeField::Kind: return tr("Kind");
		case PlcTreeField::Manufacturer: return tr("Manufacturer");
		case PlcTreeField::Type: return tr("Type");
		case PlcTreeField::OrderNumber: return tr("Order number");
		case PlcTreeField::Position: return tr("Position");
		case PlcTreeField::Catalog: return tr("Catalog");
		case PlcTreeField::Comment: return tr("Comment");
		case PlcTreeField::Address: return tr("Address");
		case PlcTreeField::Tag: return tr("Tag");
		case PlcTreeField::Function: return tr("Function");
		case PlcTreeField::Direction: return tr("Direction");
		case PlcTreeField::SignalKind: return tr("Signal");
		case PlcTreeField::DataType: return tr("Data type");
		case PlcTreeField::Number: return tr("Number");
		case PlcTreeField::Module: return tr("Module");
		case PlcTreeField::Device: return tr("Device");
		case PlcTreeField::Station: return tr("Station");
		case PlcTreeField::Status: return tr("Status");
		case PlcTreeField::Terminal: return tr("Terminal");
		case PlcTreeField::Terminals: return tr("Terminals");
	}
	return QString();
}

QString PlcTreeColumnConfig::fieldValue(
		PlcTreeNodeKind kind, PlcTreeField field,
		const PlcTreeFieldContext &context)
{
	const PlcStation *station = context.station;
	const PlcDevice *device = context.device;
	const PlcModule *module = context.module;
	const PlcNavigatorChannelInfo *channel_info = context.channel;
	switch (kind) {
		case PlcTreeNodeKind::Station:
			if (!station) return QString();
			switch (field) {
				case PlcTreeField::Name: return station->name;
				case PlcTreeField::Plant: return station->plant;
				case PlcTreeField::Location: return station->location;
				case PlcTreeField::HigherPlant: return station->higher_plant;
				case PlcTreeField::HigherLocation: return station->higher_location;
				case PlcTreeField::Comment: return station->comment;
				default: return QString();
			}
		case PlcTreeNodeKind::Device:
			if (!device) return QString();
			switch (field) {
				case PlcTreeField::Name: return device->name;
				case PlcTreeField::Label: return device->effectiveLabel();
				case PlcTreeField::ReferenceDesignation:
					return station ? device->referenceDesignation(*station)
								   : device->effectiveLabel();
				case PlcTreeField::Plant: return station ? station->plant : QString();
				case PlcTreeField::Location:
					return station ? station->location : QString();
				case PlcTreeField::Kind: return device->kind;
				case PlcTreeField::Manufacturer: return device->manufacturer;
				case PlcTreeField::Type: return device->type;
				case PlcTreeField::OrderNumber: return device->order_number;
				case PlcTreeField::Comment: return device->comment;
				case PlcTreeField::Terminals:
					return terminalSummary(device->terminals);
				default: return QString();
			}
		case PlcTreeNodeKind::Module:
			if (!module) return QString();
			switch (field) {
				case PlcTreeField::Name: return module->name;
				case PlcTreeField::Label: return module->label;
				case PlcTreeField::ReferenceDesignation:
					return station ? module->referenceDesignation(*station)
								   : module->label;
				case PlcTreeField::Position: return module->position;
				case PlcTreeField::Plant: return station ? station->plant : QString();
				case PlcTreeField::Location:
					return station ? station->location : QString();
				case PlcTreeField::Manufacturer: return module->manufacturer;
				case PlcTreeField::Type: return module->type;
				case PlcTreeField::OrderNumber: return module->order_number;
				case PlcTreeField::Catalog: return module->catalog_name;
				case PlcTreeField::Comment: return module->comment;
				case PlcTreeField::Terminals:
					return terminalSummary(module->terminals);
				default: return QString();
			}
		case PlcTreeNodeKind::Channel:
			if (!channel_info) return QString();
			switch (field) {
				case PlcTreeField::Address: return channel_info->channel.address;
				case PlcTreeField::Tag: return channel_info->channel.tag;
				case PlcTreeField::Function:
					return channel_info->channel.function_text;
				case PlcTreeField::Direction: return channel_info->channel.io_type;
				case PlcTreeField::SignalKind:
					return channel_info->channel.signal_kind;
				case PlcTreeField::DataType: return channel_info->channel.data_type;
				case PlcTreeField::Number:
					return QString::number(channel_info->channel.number);
				case PlcTreeField::Module: return channel_info->module_name;
				case PlcTreeField::Device: return channel_info->device_name;
				case PlcTreeField::Station: return channel_info->station_name;
				case PlcTreeField::Comment: return channel_info->channel.comment;
				case PlcTreeField::Status: return channel_info->channel.status;
				case PlcTreeField::Terminal: return channel_info->terminal;
				default: return QString();
			}
	}
	return QString();
}

QList<int> PlcTreeColumnConfig::fitWidths(const QList<int> &preferred,
										   int available)
{
	if (preferred.size() != 3)
		return preferred;
	const int minima[3] = {120, 120, 60};
	QList<int> widths;
	widths.reserve(3);
	for (int i = 0 ; i < 3 ; ++i)
		widths.append(qMax(preferred.at(i), minima[i]));
	int total = widths.at(0) + widths.at(1) + widths.at(2);
	if (available <= 0 || available >= total)
		return widths;
	int deficit = total - available;
	for (const int index : {2, 1, 0}) {
		const int capacity = widths.at(index) - minima[index];
		if (capacity <= 0) continue;
		const int take = qMin(deficit, capacity);
		widths[index] -= take;
		deficit -= take;
		if (deficit <= 0) break;
	}
	return widths;
}
