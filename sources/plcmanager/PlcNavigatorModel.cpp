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

namespace {

bool equalsIgnoreCase(const QString &value, const QString &expected)
{
	return value.compare(expected, Qt::CaseInsensitive) == 0;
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
	struct RawChannel {
		QUuid station_uuid, device_uuid, module_uuid;
		QString station_name, device_name, module_name, module_position;
		const PlcChannel *channel;
		QString search_text;
	};
	QList<RawChannel> raw_channels;

	for (const PlcStation &station : manager.stations) {
		m_model_uuids.insert(station.uuid);
		for (const PlcDevice &device : station.devices) {
			m_model_uuids.insert(device.uuid);
			for (const PlcModule &module : device.modules) {
				m_model_uuids.insert(module.uuid);
				for (const PlcChannel &channel : module.channels) {
					m_model_uuids.insert(channel.uuid);
					const QString search_text = [&]() {
						QStringList fields{
							station.name, station.comment, station.designation,
							station.location, device.kind, device.name,
							device.manufacturer, device.type, device.order_number,
							device.comment, module.name, module.position,
							module.manufacturer, module.type, module.order_number,
							module.comment, module.catalog_name,
							channel.tag, channel.address, channel.io_type,
							channel.signal_kind, channel.data_type,
							channel.function_text, channel.comment, channel.unit,
							channel.status, QString::number(channel.number),
							channel.scale_min, channel.scale_max,
							channel.scale_offset, channel.scale_factor};
						return fields.join(QLatin1Char('\n'));
					}();
					raw_channels.append({station.uuid, device.uuid, module.uuid,
										 station.name, device.name, module.name,
										 module.position, &channel, search_text});
					const QString address = channel.address.trimmed();
					if (!address.isEmpty())
						++address_counts[address];
					const QString tag = channel.tag.trimmed();
					if (!tag.isEmpty())
						++tag_counts[tag];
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
		if (tag.isEmpty())
			add_issue(PlcNavigatorIssueKind::MissingTag, QString());
		else if (tag_counts.value(tag) > 1)
			add_issue(PlcNavigatorIssueKind::DuplicateTag, tag);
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
