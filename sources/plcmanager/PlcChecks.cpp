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
#include "PlcChecks.h"

#include "PlcAddressing.h"
#include "PlcModel.h"
#include "qetproject.h"

#include <QHash>
#include <QSet>

#include <algorithm>

namespace {

QString uuidId(const char *prefix, const QUuid &uuid)
{
	return QLatin1String(prefix) + uuid.toString(QUuid::WithoutBraces);
}

QString terminalText(const PlcTerminal &terminal)
{
	return terminal.displayText();
}

QString formatChannelLabel(const PlcStation &, const PlcDevice &device,
					 const PlcModule &module, const PlcChannel &channel)
{
	QString module_text = module.name.trimmed();
	if (module_text.isEmpty())
		module_text = module.position.trimmed();
	return QStringLiteral("%1 / %2 / %3")
			.arg(device.effectiveLabel(), module_text,
				 PlcChecks::tr("Channel %1").arg(channel.number));
}

struct ChannelRef
{
	const PlcStation *station = nullptr;
	const PlcDevice *device = nullptr;
	const PlcModule *module = nullptr;
	const PlcChannel *channel = nullptr;
	QUuid owner_uuid;
};

QList<ChannelRef> channels(const PlcManager &manager)
{
	QList<ChannelRef> list;
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			const QUuid owner = PlcAddressing::addressOwnerUuid(manager, device);
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels)
					list << ChannelRef{&station, &device, &module, &channel, owner};
		}
	}
	return list;
}

QString schemeForOwner(const PlcManager &manager, const QUuid &owner)
{
	for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
		if (scheme.device_uuid == owner
				&& PlcAddressing::isSupportedScheme(scheme.scheme_id))
			return scheme.scheme_id.trimmed();
	return PlcAddressing::defaultSchemeId();
}

QString schemeForChannel(const PlcManager &manager, const QUuid &channel_uuid)
{
	for (const ChannelRef &ref : channels(manager))
		if (ref.channel->uuid == channel_uuid)
			return schemeForOwner(manager, ref.owner_uuid);
	return PlcAddressing::defaultSchemeId();
}

int explicitDataTypeBits(const QString &data_type)
{
	const QString type = data_type.trimmed().toLower();
	if (type == QLatin1String("bool") || type == QLatin1String("boolean")
			|| type == QLatin1String("bit"))
		return 1;
	if (type == QLatin1String("byte") || type == QLatin1String("sint")
			|| type == QLatin1String("usint") || type == QLatin1String("char"))
		return 8;
	if (type == QLatin1String("int") || type == QLatin1String("word")
			|| type == QLatin1String("uint") || type == QLatin1String("int16")
			|| type == QLatin1String("uint16"))
		return 16;
	if (type == QLatin1String("dint") || type == QLatin1String("dword")
			|| type == QLatin1String("udint") || type == QLatin1String("real")
			|| type == QLatin1String("float") || type == QLatin1String("int32")
			|| type == QLatin1String("uint32") || type == QLatin1String("time"))
		return 32;
	return 0;
}

QList<PlcChecks::Place> placesForChannel(const PlcManager &manager,
										 const QUuid &channel_uuid,
										 const QString &text)
{
	QList<PlcChecks::Place> places;
	for (const PlcPlacement &placement : manager.placements) {
		if (placement.model_uuid != channel_uuid)
			continue;
		PlcChecks::Place place;
		place.element_uuid = placement.element_uuid;
		place.folio_uuid = placement.folio_uuid;
		place.text = text;
		places << place;
	}
	return places;
}

QList<PlcChecks::Place> placesForModel(const PlcManager &manager,
									   const QUuid &model_uuid,
									   const QString &text)
{
	QList<PlcChecks::Place> places;
	for (const PlcPlacement &placement : manager.placements) {
		if (placement.model_uuid != model_uuid)
			continue;
		PlcChecks::Place place;
		place.element_uuid = placement.element_uuid;
		place.folio_uuid = placement.folio_uuid;
		place.text = text;
		places << place;
	}
	return places;
}

void addFinding(PlcChecks::Result &result, PlcChecks::Kind kind,
				const QString &text, const QStringList &ids,
				const QList<PlcChecks::Place> &places = {},
				const QString &detail = QString())
{
	PlcChecks::Finding finding;
	finding.kind = kind;
	finding.text = text;
	finding.detail = detail;
	finding.ids = ids;
	finding.places = places;
	result.findings << finding;
}

int overviewPlacementCount(const PlcManager &manager, const PlcModule &module,
						   const PlcDevice &device, const PlcStation &station,
						   const QUuid &channel_uuid)
{
	int count = 0;
	for (const PlcPlacement &placement : manager.placements) {
		if (placement.model_uuid == channel_uuid)
			continue;
		if (placement.model_uuid == module.uuid
				|| placement.model_uuid == device.uuid
				|| placement.model_uuid == station.uuid)
			++count;
	}
	return count;
}

PlcChecks::Result duplicateAddress(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	struct Entry
	{
		QUuid owner;
		QString owner_name;
		int area = 0;
		int offset = 0;
		int length = 0;
		QString address;
		ChannelRef ref;
	};
	QList<Entry> entries;
	for (const ChannelRef &ref : channels(manager)) {
		const QString raw = ref.channel->address.trimmed();
		if (raw.isEmpty())
			continue;
		const QString scheme = schemeForOwner(manager, ref.owner_uuid);
		PlcStructuredAddress parsed;
		QString error;
		if (!PlcAddressing::parse(raw, scheme, &parsed, &error)
				|| !parsed.interpreted)
			continue;
		Entry entry;
		entry.owner = ref.owner_uuid;
		entry.owner_name = ref.device->effectiveLabel();
		entry.area = int(parsed.area);
		entry.offset = parsed.offset_bits;
		entry.length = qMax(1, parsed.length_bits);
		entry.address = raw;
		entry.ref = ref;
		entries << entry;
	}
	std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
		const QString ao = a.owner.toString();
		const QString bo = b.owner.toString();
		if (ao != bo) return ao < bo;
		if (a.area != b.area) return a.area < b.area;
		if (a.offset != b.offset) return a.offset < b.offset;
		if (a.length != b.length) return a.length < b.length;
		return a.ref.channel->uuid.toString() < b.ref.channel->uuid.toString();
	});
	int index = 0;
	while (index < entries.size()) {
		const QUuid owner = entries.at(index).owner;
		const int area = entries.at(index).area;
		int group_end = index;
		while (group_end < entries.size()
			   && entries.at(group_end).owner == owner
			   && entries.at(group_end).area == area)
			++group_end;
		int cluster_start = index;
		int cluster_end = entries.at(index).offset + entries.at(index).length;
		int i = index + 1;
		while (i <= group_end) {
			const bool overlaps = i < group_end && entries.at(i).offset < cluster_end;
			if (overlaps) {
				cluster_end = qMax(cluster_end, entries.at(i).offset + entries.at(i).length);
				++i;
				continue;
			}
			if (i - cluster_start > 1) {
				QStringList descriptions;
				QStringList ids;
				QList<PlcChecks::Place> places;
				for (int k = cluster_start ; k < i ; ++k) {
					const ChannelRef &ref = entries.at(k).ref;
					const QString label = formatChannelLabel(*ref.station, *ref.device,
													   *ref.module, *ref.channel);
					descriptions << QStringLiteral("%1 (%2)").arg(label,
																  entries.at(k).address);
					ids << uuidId("plc_channel:", ref.channel->uuid);
					places << placesForChannel(manager, ref.channel->uuid, label);
				}
				ids.removeDuplicates();
				ids.sort();
				const QString owner_name = entries.at(cluster_start).owner_name;
				addFinding(result, PlcChecks::Kind::DuplicateAddress,
						   PlcChecks::tr("Overlapping PLC addresses on %1: %2")
						   .arg(owner_name, descriptions.join(QStringLiteral(", "))),
						   ids, places);
			}
			cluster_start = i;
			if (i < group_end)
				cluster_end = entries.at(i).offset + entries.at(i).length;
			++i;
		}
		index = group_end;
	}
	return result;
}

PlcChecks::Result duplicateTag(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	const bool per_owner = PlcAddressing::tagScope() == PlcTagScope::AddressOwner;
	QHash<QString, QList<ChannelRef>> groups;
	QHash<QString, QString> display_tags;
	for (const ChannelRef &ref : channels(manager)) {
		const QString tag = ref.channel->tag.trimmed();
		if (tag.isEmpty())
			continue;
		const QString key = (per_owner ? ref.owner_uuid.toString() + QLatin1Char('\n')
									   : QString()) + tag.toCaseFolded();
		groups[key] << ref;
		if (!display_tags.contains(key))
			display_tags.insert(key, tag);
	}
	QStringList keys = groups.keys();
	keys.sort();
	for (const QString &key : keys) {
		const QList<ChannelRef> &group = groups.value(key);
		if (group.size() < 2)
			continue;
		QStringList labels;
		QStringList ids;
		QList<PlcChecks::Place> places;
		for (const ChannelRef &ref : group) {
			const QString label = formatChannelLabel(*ref.station, *ref.device,
											   *ref.module, *ref.channel);
			labels << label;
			ids << uuidId("plc_channel:", ref.channel->uuid);
			places << placesForChannel(manager, ref.channel->uuid, label);
		}
		ids.removeDuplicates();
		ids.sort();
		addFinding(result, PlcChecks::Kind::DuplicateTag,
				   PlcChecks::tr("Duplicate PLC tag '%1' on %2")
				   .arg(display_tags.value(key),
						labels.join(QStringLiteral(", "))),
				   ids, places);
	}
	return result;
}

PlcChecks::Result invalidAddress(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	for (const ChannelRef &ref : channels(manager)) {
		const PlcChannel &channel = *ref.channel;
		const QString raw = channel.address.trimmed();
		if (raw.isEmpty())
			continue;
		const QString scheme = schemeForOwner(manager, ref.owner_uuid);
		PlcStructuredAddress parsed;
		QString error;
		const QString label = formatChannelLabel(*ref.station, *ref.device,
										   *ref.module, channel);
		if (!PlcAddressing::parse(raw, scheme, &parsed, &error)) {
			addFinding(result, PlcChecks::Kind::InvalidAddress,
					   PlcChecks::tr("PLC channel %1: address '%2' is invalid (%3)")
					   .arg(label, raw, error),
					   {uuidId("plc_channel:", channel.uuid)},
					   placesForChannel(manager, channel.uuid, label), error);
			continue;
		}
		QStringList issues;
		if (channel.address_offset
				&& *channel.address_offset != parsed.offset_bits)
			issues << PlcChecks::tr("offset %1 does not match address offset %2")
					  .arg(*channel.address_offset).arg(parsed.offset_bits);
		if (channel.address_length
				&& *channel.address_length != parsed.length_bits)
			issues << PlcChecks::tr("length %1 does not match address width %2")
					  .arg(*channel.address_length).arg(parsed.length_bits);
		const PlcAddressArea expected = PlcAddressing::areaForChannel(channel);
		if (expected != PlcAddressArea::Unknown && expected != parsed.area)
			issues << PlcChecks::tr("direction %1 does not match the address area")
					  .arg(channel.io_type);
		if (!issues.isEmpty())
			addFinding(result, PlcChecks::Kind::InvalidAddress,
					   PlcChecks::tr("PLC channel %1: %2")
					   .arg(label, issues.join(QStringLiteral("; "))),
					   {uuidId("plc_channel:", channel.uuid)},
					   placesForChannel(manager, channel.uuid, label),
					   issues.join(QStringLiteral("; ")));
	}
	return result;
}

PlcChecks::Result invalidTag(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	for (const ChannelRef &ref : channels(manager)) {
		const QString tag = ref.channel->tag.trimmed();
		if (tag.isEmpty())
			continue;
		QString error;
		if (PlcAddressing::isValidTag(ref.channel->tag, &error))
			continue;
		const QString label = formatChannelLabel(*ref.station, *ref.device,
										   *ref.module, *ref.channel);
		addFinding(result, PlcChecks::Kind::InvalidTag,
				   PlcChecks::tr("PLC channel %1: tag '%2' is invalid (%3)")
				   .arg(label, ref.channel->tag, error),
				   {uuidId("plc_channel:", ref.channel->uuid)},
				   placesForChannel(manager, ref.channel->uuid, label), error);
	}
	return result;
}

PlcChecks::Result datatypeMismatch(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	for (const ChannelRef &ref : channels(manager)) {
		const PlcChannel &channel = *ref.channel;
		const QString signal = channel.signal_kind.trimmed().toLower();
		const QString type = channel.data_type.trimmed();
		const QString type_lower = type.toLower();
		QStringList issues;
		if (signal == QLatin1String("analog")
				&& (type_lower == QLatin1String("bool")
					|| type_lower == QLatin1String("boolean")))
			issues << PlcChecks::tr("analog signal with data type %1").arg(type);
		if (signal == QLatin1String("digital")
				&& (type_lower == QLatin1String("real")
					|| type_lower == QLatin1String("float")
					|| type_lower == QLatin1String("double")
					|| type_lower == QLatin1String("lreal")))
			issues << PlcChecks::tr("digital signal with data type %1").arg(type);
		const int bits = explicitDataTypeBits(type);
		if (bits > 0 && channel.address_length && *channel.address_length > 0
				&& *channel.address_length != bits)
			issues << PlcChecks::tr("data type %1 needs %2 bits, channel has %3")
					  .arg(type).arg(bits).arg(*channel.address_length);
		if (bits > 0 && !channel.address.trimmed().isEmpty()) {
			const QString scheme = schemeForOwner(manager, ref.owner_uuid);
			PlcStructuredAddress parsed;
			if (PlcAddressing::parse(channel.address.trimmed(), scheme, &parsed)
					&& parsed.interpreted && parsed.length_bits != bits)
				issues << PlcChecks::tr("data type %1 needs %2 bits, address has %3")
						  .arg(type).arg(bits).arg(parsed.length_bits);
		}
		if (!issues.isEmpty()) {
			const QString label = formatChannelLabel(*ref.station, *ref.device,
											   *ref.module, channel);
			addFinding(result, PlcChecks::Kind::DataTypeMismatch,
					   PlcChecks::tr("PLC channel %1: %2")
					   .arg(label, issues.join(QStringLiteral("; "))),
					   {uuidId("plc_channel:", channel.uuid)},
					   placesForChannel(manager, channel.uuid, label),
					   issues.join(QStringLiteral("; ")));
		}
	}
	return result;
}

PlcChecks::Result structure(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	auto add = [&result](const QString &text, const QStringList &ids) {
		addFinding(result, PlcChecks::Kind::Structure, text, ids);
	};
	for (const PlcStation &station : manager.stations) {
		if (station.uuid.isNull())
			add(PlcChecks::tr("PLC station '%1' has no UUID")
				.arg(station.name), {uuidId("plc_station:", QUuid())});
		for (const PlcDevice &device : station.devices) {
			const QString label = device.effectiveLabel();
			if (device.uuid.isNull())
				add(PlcChecks::tr("PLC device '%1' has no UUID").arg(label),
					{uuidId("plc_device:", QUuid())});
			if (!device.address_owner_uuid.isNull()
					&& !manager.device(device.address_owner_uuid))
				add(PlcChecks::tr("PLC device %1 refers to a missing address owner")
					.arg(label),
					{uuidId("plc_device:", device.uuid)});
			if (!device.parent_uuid.isNull()
					&& !manager.device(device.parent_uuid))
				add(PlcChecks::tr("PLC device %1 refers to a missing parent device")
					.arg(label),
					{uuidId("plc_device:", device.uuid)});
			for (const PlcModule &module : device.modules) {
				const QString module_text = module.name.trimmed().isEmpty()
						? module.position.trimmed() : module.name.trimmed();
				const QString module_label = QStringLiteral("%1 / %2")
						.arg(label, module_text);
				if (module.uuid.isNull())
					add(PlcChecks::tr("PLC module %1 has no UUID").arg(module_label),
						{uuidId("plc_module:", QUuid())});
				for (const PlcChannel &channel : module.channels) {
					if (channel.uuid.isNull())
						add(PlcChecks::tr("PLC channel %1 has no UUID")
							.arg(formatChannelLabel(station, device, module, channel)),
							{uuidId("plc_channel:", QUuid())});
				}
			}
		}
	}
	return result;
}

PlcChecks::Result placements(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	QSet<QUuid> model_uuids;
	for (const PlcStation &station : manager.stations) {
		model_uuids.insert(station.uuid);
		for (const PlcDevice &device : station.devices) {
			model_uuids.insert(device.uuid);
			for (const PlcModule &module : device.modules) {
				model_uuids.insert(module.uuid);
				for (const PlcChannel &channel : module.channels)
					model_uuids.insert(channel.uuid);
			}
		}
	}
	for (const PlcPlacement &placement : manager.placements) {
		const bool missing_target = placement.model_uuid.isNull()
				|| !model_uuids.contains(placement.model_uuid);
		const bool missing_folio = placement.folio_uuid.isNull();
		if (!missing_target && !missing_folio)
			continue;
		const QString text = missing_target
				? PlcChecks::tr("Orphaned PLC placement (model object no longer exists)")
				: PlcChecks::tr("PLC placement without a folio");
		PlcChecks::Place place;
		place.element_uuid = placement.element_uuid;
		place.folio_uuid = placement.folio_uuid;
		place.text = text;
		addFinding(result, PlcChecks::Kind::Placements, text,
				   {uuidId("plc_placement:", placement.uuid)},
				   place.element_uuid.isNull() && place.folio_uuid.isNull()
				   ? QList<PlcChecks::Place>() : QList<PlcChecks::Place>{place});
	}
	for (const ChannelRef &ref : channels(manager)) {
		QList<const PlcPlacement *> direct;
		for (const PlcPlacement &placement : manager.placements)
			if (placement.model_uuid == ref.channel->uuid)
				direct << &placement;
		const QString label = formatChannelLabel(*ref.station, *ref.device,
										   *ref.module, *ref.channel);
		QList<PlcChecks::Place> places = placesForChannel(
					manager, ref.channel->uuid, label);
		if (direct.size() > 1) {
			QStringList ids{uuidId("plc_channel:", ref.channel->uuid)};
			for (const PlcPlacement *placement : direct)
				ids << uuidId("plc_placement:", placement->uuid);
			ids.sort();
			addFinding(result, PlcChecks::Kind::Placements,
					   PlcChecks::tr("PLC channel %1 is placed %2 times")
					   .arg(label).arg(direct.size()), ids, places);
		}
		if (!direct.isEmpty()
				&& overviewPlacementCount(manager, *ref.module, *ref.device,
										  *ref.station, ref.channel->uuid) == 0) {
			addFinding(result, PlcChecks::Kind::Placements,
					   PlcChecks::tr("Overview missing for placed PLC channel %1")
					   .arg(label),
					   {uuidId("plc_channel:", ref.channel->uuid)},
					   places);
		}
	}
	return result;
}

PlcChecks::Result modules(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			for (const PlcModule &module : device.modules) {
				const QString module_text = module.name.trimmed().isEmpty()
						? module.position.trimmed() : module.name.trimmed();
				const QString label = QStringLiteral("%1 / %2")
						.arg(device.effectiveLabel(), module_text);
				const QList<PlcChecks::Place> places = placesForModel(
							manager, module.uuid, label);
				if (module.catalog_uuid.isNull()
						&& module.catalog_name.trimmed().isEmpty())
					addFinding(result, PlcChecks::Kind::Modules,
							   PlcChecks::tr("PLC module %1 is not in a catalog")
							   .arg(label),
							   {uuidId("plc_module:", module.uuid)}, places);
				if (module.order_number.trimmed().isEmpty())
					addFinding(result, PlcChecks::Kind::Modules,
							   PlcChecks::tr("PLC module %1 has no order number")
							   .arg(label),
							   {uuidId("plc_module:", module.uuid)}, places);
			}
		}
	}
	return result;
}

PlcChecks::Result unusedChannels(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	QSet<QUuid> placed_channels;
	for (const PlcPlacement &placement : manager.placements)
		placed_channels.insert(placement.model_uuid);
	for (const ChannelRef &ref : channels(manager)) {
		const QString address = ref.channel->address.trimmed();
		const QString tag = ref.channel->tag.trimmed();
		if (!address.isEmpty() || !tag.isEmpty()
				|| placed_channels.contains(ref.channel->uuid))
			continue;
		const QString label = formatChannelLabel(*ref.station, *ref.device,
										   *ref.module, *ref.channel);
		addFinding(result, PlcChecks::Kind::UnusedChannels,
				   PlcChecks::tr("Free PLC channel %1").arg(label),
				   {uuidId("plc_channel:", ref.channel->uuid)},
				   placesForModel(manager, ref.module->uuid, label));
	}
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			for (const PlcModule &module : device.modules) {
				if (!module.channels.isEmpty())
					continue;
				const QString module_text = module.name.trimmed().isEmpty()
						? module.position.trimmed() : module.name.trimmed();
				const QString label = QStringLiteral("%1 / %2")
						.arg(device.effectiveLabel(), module_text);
				addFinding(result, PlcChecks::Kind::UnusedChannels,
						   PlcChecks::tr("PLC module %1 has no channels").arg(label),
						   {uuidId("plc_module:", module.uuid)},
						   placesForModel(manager, module.uuid, label));
			}
		}
	}
	return result;
}

PlcChecks::Result references(QETProject *project)
{
	PlcChecks::Result result;
	const PlcManager &manager = project->plcManager();
	QHash<QUuid, const PlcChannel *> channel_by_uuid;
	for (const ChannelRef &ref : channels(manager))
		channel_by_uuid.insert(ref.channel->uuid, ref.channel);

	QHash<QUuid, QList<const PlcTargetRef *>> targets_by_channel;
	for (const PlcTargetRef &target : manager.target_refs) {
		if (!channel_by_uuid.contains(target.channel_uuid)) {
			addFinding(result, PlcChecks::Kind::References,
					   PlcChecks::tr("Field device reference points to a missing PLC channel"),
					   {uuidId("plc_target_ref:", target.uuid)});
			continue;
		}
		if (target.role.trimmed() == QLatin1String("field_device"))
			targets_by_channel[target.channel_uuid] << &target;
	}
	QStringList channel_keys;
	for (auto it = targets_by_channel.constBegin() ;
		 it != targets_by_channel.constEnd() ; ++it)
		channel_keys << it.key().toString();
	channel_keys.sort();
	for (const QString &key : channel_keys) {
		const QUuid channel_uuid(key);
		const QList<const PlcTargetRef *> &group = targets_by_channel.value(channel_uuid);
		QSet<QString> devices;
		for (const PlcTargetRef *target : group)
			devices.insert((target->comment.trimmed() + QLatin1Char('|')
							+ target->target_uuid.toString()).trimmed());
		if (devices.size() <= 1 && group.size() <= 1)
			continue;
		QStringList ids{uuidId("plc_channel:", channel_uuid)};
		for (const PlcTargetRef *target : group)
			ids << uuidId("plc_target_ref:", target->uuid);
		ids.removeDuplicates();
		ids.sort();
		const QString label = PlcChecks::channelLabel(project, channel_uuid);
		addFinding(result, PlcChecks::Kind::References,
				   PlcChecks::tr("PLC channel %1 has conflicting field device assignments")
				   .arg(label), ids, placesForChannel(manager, channel_uuid, label));
	}

	QHash<QString, QList<const PlcTerminalRef *>> terminal_assignments;
	for (const PlcTerminalRef &terminal_ref : manager.terminal_refs) {
		if (!channel_by_uuid.contains(terminal_ref.channel_uuid)) {
			addFinding(result, PlcChecks::Kind::References,
					   PlcChecks::tr("Terminal reference points to a missing PLC channel"),
					   {uuidId("plc_terminal_ref:", terminal_ref.uuid)});
			continue;
		}
		QString key;
		if (!terminal_ref.element_uuid.isNull())
			key = QStringLiteral("e:") + terminal_ref.element_uuid.toString();
		else if (!terminal_ref.terminal_uuid.isNull())
			key = QStringLiteral("t:") + terminal_ref.terminal_uuid.toString();
		else if (!terminal_ref.strip_uuid.isNull())
			key = QStringLiteral("s:") + terminal_ref.strip_uuid.toString();
		else
			continue;
		terminal_assignments[key] << &terminal_ref;
	}
	QStringList terminal_keys = terminal_assignments.keys();
	terminal_keys.sort();
	for (const QString &key : terminal_keys) {
		const QList<const PlcTerminalRef *> &group = terminal_assignments.value(key);
		if (group.size() < 2)
			continue;
		QStringList labels;
		QStringList ids;
		QList<PlcChecks::Place> places;
		for (const PlcTerminalRef *ref : group) {
			const QString label = PlcChecks::channelLabel(project, ref->channel_uuid);
			labels << label;
			ids << uuidId("plc_terminal_ref:", ref->uuid);
			ids << uuidId("plc_channel:", ref->channel_uuid);
			places << placesForChannel(manager, ref->channel_uuid, label);
		}
		ids.removeDuplicates();
		ids.sort();
		addFinding(result, PlcChecks::Kind::References,
				   PlcChecks::tr("PLC terminal is assigned more than once: %1")
				   .arg(labels.join(QStringLiteral(", "))),
				   ids, places);
	}
	return result;
}

} // namespace

QList<PlcChecks::Kind> PlcChecks::kinds()
{
	return {Kind::DuplicateAddress, Kind::DuplicateTag, Kind::InvalidAddress,
			Kind::InvalidTag, Kind::DataTypeMismatch, Kind::Structure,
			Kind::Placements, Kind::Modules, Kind::UnusedChannels,
			Kind::References};
}

QString PlcChecks::id(Kind kind)
{
	switch (kind) {
		case Kind::DuplicateAddress: return QStringLiteral("DuplicateAddress");
		case Kind::DuplicateTag: return QStringLiteral("DuplicateTag");
		case Kind::InvalidAddress: return QStringLiteral("InvalidAddress");
		case Kind::InvalidTag: return QStringLiteral("InvalidTag");
		case Kind::DataTypeMismatch: return QStringLiteral("DataTypeMismatch");
		case Kind::Structure: return QStringLiteral("Structure");
		case Kind::Placements: return QStringLiteral("Placements");
		case Kind::Modules: return QStringLiteral("Modules");
		case Kind::UnusedChannels: return QStringLiteral("UnusedChannels");
		case Kind::References: return QStringLiteral("References");
	}
	return QString();
}

QString PlcChecks::title(Kind kind)
{
	switch (kind) {
		case Kind::DuplicateAddress:
			return tr("PLC addresses used twice or overlapping");
		case Kind::DuplicateTag:
			return tr("Duplicate PLC tags");
		case Kind::InvalidAddress:
			return tr("Invalid PLC addresses");
		case Kind::InvalidTag:
			return tr("Invalid PLC tags");
		case Kind::DataTypeMismatch:
			return tr("PLC data types and signal kinds");
		case Kind::Structure:
			return tr("PLC model structure");
		case Kind::Placements:
			return tr("PLC placements and overviews");
		case Kind::Modules:
			return tr("PLC modules without catalog or order number");
		case Kind::UnusedChannels:
			return tr("Free PLC channels and unused modules");
		case Kind::References:
			return tr("PLC field device and terminal assignments");
	}
	return QString();
}

QString PlcChecks::toolTip(Kind kind)
{
	switch (kind) {
		case Kind::DuplicateAddress:
			return tr("Channels of the same CPU whose PLC addresses overlap, "
					  "including the same address used twice.");
		case Kind::DuplicateTag:
			return tr("PLC channels sharing a tag in the configured tag scope "
					  "(address owner or project).");
		case Kind::InvalidAddress:
			return tr("PLC channels whose address cannot be read as the CPU's "
					  "address scheme, or whose offset, width or direction does "
					  "not match the address.");
		case Kind::InvalidTag:
			return tr("PLC channels whose tag does not follow the tag rules "
					  "(starts with a letter or underscore, letters, digits, "
					  "underscore only).");
		case Kind::DataTypeMismatch:
			return tr("PLC channels whose data type does not fit the signal kind "
					  "or the address width.");
		case Kind::Structure:
			return tr("PLC model objects with missing UUIDs or references to "
					  "missing devices.");
		case Kind::Placements:
			return tr("PLC channels placed more than once, channels whose overview "
					  "is missing, and orphaned or folio-less placements.");
		case Kind::Modules:
			return tr("PLC modules that are not linked to a catalog or that have "
					  "no order number.");
		case Kind::UnusedChannels:
			return tr("PLC channels with neither address, tag nor placement, and "
					  "modules without channels. A hint; off until switched on in "
					  "the project properties.");
		case Kind::References:
			return tr("Field device and terminal references to missing channels, "
					  "conflicting field devices and terminals assigned more than once.");
	}
	return QString();
}

bool PlcChecks::offByDefault(Kind kind)
{
	return kind == Kind::UnusedChannels;
}

PlcChecks::Result PlcChecks::run(QETProject *project, Kind kind)
{
	Result result;
	if (!project)
		return result;
	switch (kind) {
		case Kind::DuplicateAddress: return duplicateAddress(project);
		case Kind::DuplicateTag: return duplicateTag(project);
		case Kind::InvalidAddress: return invalidAddress(project);
		case Kind::InvalidTag: return invalidTag(project);
		case Kind::DataTypeMismatch: return datatypeMismatch(project);
		case Kind::Structure: return structure(project);
		case Kind::Placements: return placements(project);
		case Kind::Modules: return modules(project);
		case Kind::UnusedChannels: return unusedChannels(project);
		case Kind::References: return references(project);
	}
	return result;
}

QString PlcChecks::schemeId(QETProject *project, const QUuid &channel_uuid)
{
	if (!project)
		return PlcAddressing::defaultSchemeId();
	return schemeForChannel(project->plcManager(), channel_uuid);
}

QString PlcChecks::channelLabel(QETProject *project, const QUuid &channel_uuid)
{
	if (!project)
		return channel_uuid.toString();
	for (const ChannelRef &ref : channels(project->plcManager()))
		if (ref.channel->uuid == channel_uuid)
			return formatChannelLabel(*ref.station, *ref.device, *ref.module, *ref.channel);
	return channel_uuid.toString();
}
