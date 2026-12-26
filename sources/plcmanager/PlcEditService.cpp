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
#include "PlcEditService.h"

#include "PlcManagerCommand.h"
#include "qetproject.h"

#include <QSet>
#include <QUndoStack>

namespace {

struct DeviceLocation {
	PlcStation *station = nullptr;
	PlcDevice *device = nullptr;
	int station_index = -1;
	int device_index = -1;
};

struct ModuleLocation {
	PlcStation *station = nullptr;
	PlcDevice *device = nullptr;
	PlcModule *module = nullptr;
	int station_index = -1;
	int device_index = -1;
	int module_index = -1;
};

struct ChannelLocation {
	PlcStation *station = nullptr;
	PlcDevice *device = nullptr;
	PlcModule *module = nullptr;
	PlcChannel *channel = nullptr;
	int station_index = -1;
	int device_index = -1;
	int module_index = -1;
	int channel_index = -1;
};

PlcStation *findStation(PlcManager &manager, const QUuid &uuid, int *index = nullptr)
{
	for (int i = 0 ; i < manager.stations.size() ; ++i) {
		if (manager.stations.at(i).uuid == uuid) {
			if (index) *index = i;
			return &manager.stations[i];
		}
	}
	return nullptr;
}

DeviceLocation findDevice(PlcManager &manager, const QUuid &uuid)
{
	DeviceLocation result;
	for (int s = 0 ; s < manager.stations.size() ; ++s) {
		PlcStation &station = manager.stations[s];
		for (int d = 0 ; d < station.devices.size() ; ++d) {
			if (station.devices.at(d).uuid == uuid) {
				result.station = &station;
				result.device = &station.devices[d];
				result.station_index = s;
				result.device_index = d;
				return result;
			}
		}
	}
	return result;
}

ModuleLocation findModule(PlcManager &manager, const QUuid &uuid)
{
	ModuleLocation result;
	for (int s = 0 ; s < manager.stations.size() ; ++s) {
		PlcStation &station = manager.stations[s];
		for (int d = 0 ; d < station.devices.size() ; ++d) {
			PlcDevice &device = station.devices[d];
			for (int m = 0 ; m < device.modules.size() ; ++m) {
				if (device.modules.at(m).uuid == uuid) {
					result.station = &station;
					result.device = &device;
					result.module = &device.modules[m];
					result.station_index = s;
					result.device_index = d;
					result.module_index = m;
					return result;
				}
			}
		}
	}
	return result;
}

ChannelLocation findChannel(PlcManager &manager, const QUuid &uuid)
{
	ChannelLocation result;
	for (int s = 0 ; s < manager.stations.size() ; ++s) {
		PlcStation &station = manager.stations[s];
		for (int d = 0 ; d < station.devices.size() ; ++d) {
			PlcDevice &device = station.devices[d];
			for (int m = 0 ; m < device.modules.size() ; ++m) {
				PlcModule &module = device.modules[m];
				for (int c = 0 ; c < module.channels.size() ; ++c) {
					if (module.channels.at(c).uuid == uuid) {
						result.station = &station;
						result.device = &device;
						result.module = &module;
						result.channel = &module.channels[c];
						result.station_index = s;
						result.device_index = d;
						result.module_index = m;
						result.channel_index = c;
						return result;
					}
				}
			}
		}
	}
	return result;
}

QSet<QUuid> collectUuids(const PlcManager &manager)
{
	QSet<QUuid> uuids;
	for (const PlcStation &station : manager.stations) {
		uuids.insert(station.uuid);
		for (const PlcDevice &device : station.devices) {
			uuids.insert(device.uuid);
			for (const PlcTerminal &terminal : device.terminals)
				uuids.insert(terminal.uuid);
			for (const PlcModule &module : device.modules) {
				uuids.insert(module.uuid);
				for (const PlcTerminal &terminal : module.terminals)
					uuids.insert(terminal.uuid);
				for (const PlcChannel &channel : module.channels)
					uuids.insert(channel.uuid);
			}
		}
	}
	for (const PlcPlacement &placement : manager.placements)
		uuids.insert(placement.uuid);
	for (const PlcTerminalRef &ref : manager.terminal_refs)
		uuids.insert(ref.uuid);
	for (const PlcTargetRef &ref : manager.target_refs)
		uuids.insert(ref.uuid);
	for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
		uuids.insert(scheme.uuid);
	return uuids;
}

bool prepareUuid(QUuid &uuid, QSet<QUuid> &used)
{
	if (uuid.isNull())
		uuid = QUuid::createUuid();
	if (used.contains(uuid))
		return false;
	used.insert(uuid);
	return true;
}

bool prepareChannel(PlcChannel &channel, QSet<QUuid> &used)
{
	return prepareUuid(channel.uuid, used);
}

bool terminalExists(const PlcModule &module, const QUuid &uuid)
{
	if (uuid.isNull())
		return false;
	for (const PlcTerminal &terminal : module.terminals)
		if (terminal.uuid == uuid)
			return true;
	return false;
}

bool terminalUsedByOtherChannel(const PlcModule &module, const QUuid &terminal_uuid,
								const QUuid &channel_uuid)
{
	if (terminal_uuid.isNull())
		return false;
	for (const PlcChannel &channel : module.channels)
		if (channel.uuid != channel_uuid && channel.terminal_uuid == terminal_uuid)
			return true;
	return false;
}

void clearMissingTerminalRefs(PlcModule &module)
{
	for (PlcChannel &channel : module.channels)
		if (!channel.terminal_uuid.isNull()
				&& !terminalExists(module, channel.terminal_uuid))
			channel.terminal_uuid = QUuid();
}

bool prepareModule(PlcModule &module, QSet<QUuid> &used)
{
	if (!prepareUuid(module.uuid, used))
		return false;
	for (PlcTerminal &terminal : module.terminals)
		if (!prepareUuid(terminal.uuid, used))
			return false;
	for (PlcChannel &channel : module.channels) {
		if (!prepareChannel(channel, used))
			return false;
		if (!channel.terminal_uuid.isNull()
				&& !terminalExists(module, channel.terminal_uuid))
			channel.terminal_uuid = QUuid();
	}
	return true;
}

bool prepareDevice(PlcDevice &device, QSet<QUuid> &used)
{
	if (!prepareUuid(device.uuid, used))
		return false;
	for (PlcTerminal &terminal : device.terminals)
		if (!prepareUuid(terminal.uuid, used))
			return false;
	for (PlcModule &module : device.modules)
		if (!prepareModule(module, used))
			return false;
	return true;
}

bool prepareStation(PlcStation &station, QSet<QUuid> &used)
{
	if (!prepareUuid(station.uuid, used))
		return false;
	for (PlcDevice &device : station.devices)
		if (!prepareDevice(device, used))
			return false;
	return true;
}

bool pushChange(QETProject *project, const PlcManager &before,
				const PlcManager &after, const QString &text)
{
	if (!project || !project->undoStack() || before == after)
		return false;
	project->undoStack()->push(new PlcManagerCommand(project, before, after, text));
	return true;
}

QUuid addModuleInternal(QETProject *project, const QUuid &device_uuid,
						PlcModule module, int index, const QString &text)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	DeviceLocation location = findDevice(after, device_uuid);
	if (!location.device) return QUuid();
	QSet<QUuid> used = collectUuids(after);
	if (!prepareModule(module, used)) return QUuid();
	if (module.position.trimmed().isEmpty())
		module.position = QString::number(location.device->modules.size() + 1);
	const int insertion = index < 0
			? location.device->modules.size()
			: qBound(0, index, location.device->modules.size());
	location.device->modules.insert(insertion, module);
	if (!pushChange(project, before, after, text))
		return QUuid();
	return module.uuid;
}

} // namespace

QUuid PlcEditService::addStation(QETProject *project, const PlcStation &station,
								 int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	PlcStation added = station;
	QSet<QUuid> used = collectUuids(after);
	if (!prepareStation(added, used))
		return QUuid();
	const int insertion = index < 0 ? after.stations.size()
									: qBound(0, index, after.stations.size());
	after.stations.insert(insertion, added);
	if (!pushChange(project, before, after, tr("Add station")))
		return QUuid();
	return added.uuid;
}

QUuid PlcEditService::addDevice(QETProject *project, const QUuid &station_uuid,
								const PlcDevice &device, int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	PlcStation *station = findStation(after, station_uuid);
	if (!station) return QUuid();
	PlcDevice added = device;
	QSet<QUuid> used = collectUuids(after);
	if (!prepareDevice(added, used))
		return QUuid();
	const int insertion = index < 0 ? station->devices.size()
									: qBound(0, index, station->devices.size());
	station->devices.insert(insertion, added);
	if (!pushChange(project, before, after, tr("Add device")))
		return QUuid();
	return added.uuid;
}

QUuid PlcEditService::addDeviceFromCatalog(QETProject *project,
										   const QUuid &station_uuid,
										   const PlcCatalog &catalog,
										   const QUuid &catalog_device_uuid,
										   int index)
{
	const PlcCatalogDevice *source = catalog.device(catalog_device_uuid);
	if (!source) return QUuid();
	return addDevice(project, station_uuid,
					 source->instantiate(catalog), index);
}

QUuid PlcEditService::addModule(QETProject *project, const QUuid &device_uuid,
								const PlcModule &module, int index)
{
	return addModuleInternal(project, device_uuid, module, index, tr("Add module"));
}

QUuid PlcEditService::addChannel(QETProject *project, const QUuid &module_uuid,
								 const PlcChannel &channel, int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ModuleLocation location = findModule(after, module_uuid);
	if (!location.module) return QUuid();
	PlcChannel added = channel;
	QSet<QUuid> used = collectUuids(after);
	if (!prepareChannel(added, used))
		return QUuid();
	if (!added.terminal_uuid.isNull()
			&& (!terminalExists(*location.module, added.terminal_uuid)
				|| terminalUsedByOtherChannel(*location.module, added.terminal_uuid,
											 added.uuid)))
		added.terminal_uuid = QUuid();
	const int insertion = index < 0 ? location.module->channels.size()
									: qBound(0, index, location.module->channels.size());
	location.module->channels.insert(insertion, added);
	if (!pushChange(project, before, after, tr("Add channel")))
		return QUuid();
	return added.uuid;
}

QUuid PlcEditService::addModuleFromCatalog(QETProject *project,
										   const QUuid &device_uuid,
										   const PlcCatalog &catalog,
										   const QUuid &catalog_module_uuid,
										   int index)
{
	const PlcCatalogModule *source = catalog.module(catalog_module_uuid);
	if (!source) return QUuid();
	return addModuleInternal(project, device_uuid,
							 source->instantiate(catalog), index,
							 tr("Add module from catalog"));
}

bool PlcEditService::editStation(QETProject *project, const PlcStation &station)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	PlcStation *existing = findStation(after, station.uuid);
	if (!existing) return false;
	*existing = station;
	return pushChange(project, before, after, tr("Edit station"));
}

bool PlcEditService::editDevice(QETProject *project, const PlcDevice &device)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	DeviceLocation location = findDevice(after, device.uuid);
	if (!location.device) return false;
	*location.device = device;
	return pushChange(project, before, after, tr("Edit device"));
}

bool PlcEditService::editModule(QETProject *project, const PlcModule &module)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ModuleLocation location = findModule(after, module.uuid);
	if (!location.module) return false;
	*location.module = module;
	clearMissingTerminalRefs(*location.module);
	return pushChange(project, before, after, tr("Edit module"));
}

bool PlcEditService::editChannel(QETProject *project, const PlcChannel &channel)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ChannelLocation location = findChannel(after, channel.uuid);
	if (!location.channel) return false;
	*location.channel = channel;
	if (!location.channel->terminal_uuid.isNull()
			&& (!terminalExists(*location.module, location.channel->terminal_uuid)
				|| terminalUsedByOtherChannel(*location.module,
											  location.channel->terminal_uuid,
											  location.channel->uuid)))
		location.channel->terminal_uuid = QUuid();
	return pushChange(project, before, after, tr("Edit channel"));
}

bool PlcEditService::editChannels(QETProject *project,
								  const QList<PlcChannel> &channels,
								  const QString &text)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	bool changed = false;
	for (const PlcChannel &channel : channels) {
		ChannelLocation location = findChannel(after, channel.uuid);
		if (!location.channel) continue;
		if (*location.channel != channel) {
			*location.channel = channel;
			if (!location.channel->terminal_uuid.isNull()
					&& (!terminalExists(*location.module, location.channel->terminal_uuid)
						|| terminalUsedByOtherChannel(*location.module,
													  location.channel->terminal_uuid,
													  location.channel->uuid)))
				location.channel->terminal_uuid = QUuid();
			changed = true;
		}
	}
	if (!changed) return false;
	return pushChange(project, before, after,
					  text.isEmpty() ? tr("Edit channels") : text);
}

bool PlcEditService::removeStation(QETProject *project, const QUuid &uuid)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	int index = -1;
	if (!findStation(after, uuid, &index)) return false;
	after.stations.removeAt(index);
	return pushChange(project, before, after, tr("Delete station"));
}

bool PlcEditService::removeDevice(QETProject *project, const QUuid &uuid)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	DeviceLocation location = findDevice(after, uuid);
	if (!location.device) return false;
	location.station->devices.removeAt(location.device_index);
	return pushChange(project, before, after, tr("Delete device"));
}

bool PlcEditService::removeModule(QETProject *project, const QUuid &uuid)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ModuleLocation location = findModule(after, uuid);
	if (!location.module) return false;
	location.device->modules.removeAt(location.module_index);
	return pushChange(project, before, after, tr("Delete module"));
}

bool PlcEditService::removeChannel(QETProject *project, const QUuid &uuid)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ChannelLocation location = findChannel(after, uuid);
	if (!location.channel) return false;
	location.module->channels.removeAt(location.channel_index);
	return pushChange(project, before, after, tr("Delete channel"));
}

bool PlcEditService::removeChannels(QETProject *project,
									const QList<QUuid> &uuids,
									const QString &text)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	bool changed = false;
	for (const QUuid &uuid : uuids) {
		ChannelLocation location = findChannel(after, uuid);
		if (!location.channel) continue;
		location.module->channels.removeAt(location.channel_index);
		changed = true;
	}
	if (!changed) return false;
	return pushChange(project, before, after,
					  text.isEmpty() ? tr("Delete channels") : text);
}

QUuid PlcEditService::duplicateStation(QETProject *project, const QUuid &uuid,
									   int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	int source_index = -1;
	PlcStation *source = findStation(after, uuid, &source_index);
	if (!source) return QUuid();
	PlcStation copy = source->copied();
	const int insertion = index < 0
			? source_index + 1
			: qBound(0, index, after.stations.size());
	after.stations.insert(insertion, copy);
	if (!pushChange(project, before, after, tr("Duplicate station")))
		return QUuid();
	return copy.uuid;
}

QUuid PlcEditService::duplicateDevice(QETProject *project, const QUuid &uuid,
									  int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	DeviceLocation location = findDevice(after, uuid);
	if (!location.device) return QUuid();
	PlcDevice copy = location.device->copied();
	const int insertion = index < 0
			? location.device_index + 1
			: qBound(0, index, location.station->devices.size());
	location.station->devices.insert(insertion, copy);
	if (!pushChange(project, before, after, tr("Duplicate device")))
		return QUuid();
	return copy.uuid;
}

QUuid PlcEditService::duplicateModule(QETProject *project, const QUuid &uuid,
									  int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ModuleLocation location = findModule(after, uuid);
	if (!location.module) return QUuid();
	PlcModule copy = location.module->copied();
	const int insertion = index < 0
			? location.module_index + 1
			: qBound(0, index, location.device->modules.size());
	location.device->modules.insert(insertion, copy);
	if (!pushChange(project, before, after, tr("Duplicate module")))
		return QUuid();
	return copy.uuid;
}

QUuid PlcEditService::duplicateChannel(QETProject *project, const QUuid &uuid,
									   int index)
{
	if (!project) return QUuid();
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ChannelLocation location = findChannel(after, uuid);
	if (!location.channel) return QUuid();
	PlcChannel copy = location.channel->copied();
	copy.terminal_uuid = QUuid();
	const int insertion = index < 0
			? location.channel_index + 1
			: qBound(0, index, location.module->channels.size());
	location.module->channels.insert(insertion, copy);
	if (!pushChange(project, before, after, tr("Duplicate channel")))
		return QUuid();
	return copy.uuid;
}

bool PlcEditService::moveStation(QETProject *project, const QUuid &uuid, int index)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	int old_index = -1;
	if (!findStation(after, uuid, &old_index) || index < 0)
		return false;
	const int target = qBound(0, index, after.stations.size() - 1);
	if (target == old_index) return false;
	PlcStation station = after.stations.takeAt(old_index);
	after.stations.insert(target, station);
	return pushChange(project, before, after, tr("Move station"));
}

bool PlcEditService::moveDevice(QETProject *project, const QUuid &uuid,
								const QUuid &target_station_uuid, int index)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	DeviceLocation source = findDevice(after, uuid);
	PlcStation *target_station = findStation(after, target_station_uuid);
	if (!source.device || !target_station) return false;
	if (source.station == target_station) {
		const int target = index < 0 ? target_station->devices.size() - 1
									 : qBound(0, index, target_station->devices.size() - 1);
		if (target == source.device_index) return false;
		PlcDevice device = target_station->devices.takeAt(source.device_index);
		target_station->devices.insert(target, device);
		return pushChange(project, before, after, tr("Move device"));
	}
	PlcDevice device = source.station->devices.takeAt(source.device_index);
	const int insertion = index < 0 ? target_station->devices.size()
									: qBound(0, index, target_station->devices.size());
	target_station->devices.insert(insertion, device);
	return pushChange(project, before, after, tr("Move device"));
}

bool PlcEditService::moveModule(QETProject *project, const QUuid &uuid,
								const QUuid &target_device_uuid, int index)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ModuleLocation source = findModule(after, uuid);
	DeviceLocation target = findDevice(after, target_device_uuid);
	if (!source.module || !target.device) return false;
	if (source.device == target.device) {
		const int target_index = index < 0
				? target.device->modules.size() - 1
				: qBound(0, index, target.device->modules.size() - 1);
		if (target_index == source.module_index) return false;
		PlcModule module = target.device->modules.takeAt(source.module_index);
		target.device->modules.insert(target_index, module);
		return pushChange(project, before, after, tr("Move module"));
	}
	PlcModule module = source.device->modules.takeAt(source.module_index);
	const int insertion = index < 0 ? target.device->modules.size()
									: qBound(0, index, target.device->modules.size());
	target.device->modules.insert(insertion, module);
	return pushChange(project, before, after, tr("Move module"));
}

bool PlcEditService::moveChannel(QETProject *project, const QUuid &uuid,
								 const QUuid &target_module_uuid, int index)
{
	if (!project) return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	ChannelLocation source = findChannel(after, uuid);
	ModuleLocation target = findModule(after, target_module_uuid);
	if (!source.channel || !target.module) return false;
	if (source.module == target.module) {
		const int target_index = index < 0
				? target.module->channels.size() - 1
				: qBound(0, index, target.module->channels.size() - 1);
		if (target_index == source.channel_index) return false;
		PlcChannel channel = target.module->channels.takeAt(source.channel_index);
		target.module->channels.insert(target_index, channel);
		return pushChange(project, before, after, tr("Move channel"));
	}
	PlcChannel channel = source.module->channels.takeAt(source.channel_index);
	if (!channel.terminal_uuid.isNull()
			&& !terminalExists(*target.module, channel.terminal_uuid))
		channel.terminal_uuid = QUuid();
	const int insertion = index < 0 ? target.module->channels.size()
									: qBound(0, index, target.module->channels.size());
	target.module->channels.insert(insertion, channel);
	return pushChange(project, before, after, tr("Move channel"));
}

bool PlcEditService::moveStationBy(QETProject *project, const QUuid &uuid, int delta)
{
	if (!project || delta == 0) return false;
	const PlcManager &manager = project->plcManager();
	for (int i = 0 ; i < manager.stations.size() ; ++i) {
		if (manager.stations.at(i).uuid == uuid) {
			const int target = i + delta;
			if (target < 0 || target >= manager.stations.size())
				return false;
			return moveStation(project, uuid, target);
		}
	}
	return false;
}

bool PlcEditService::moveDeviceBy(QETProject *project, const QUuid &uuid, int delta)
{
	if (!project || delta == 0) return false;
	const PlcManager &manager = project->plcManager();
	for (const PlcStation &station : manager.stations)
		for (int i = 0 ; i < station.devices.size() ; ++i) {
			if (station.devices.at(i).uuid == uuid) {
				const int target = i + delta;
				if (target < 0 || target >= station.devices.size())
					return false;
				return moveDevice(project, uuid, station.uuid, target);
			}
		}
	return false;
}

bool PlcEditService::moveModuleBy(QETProject *project, const QUuid &uuid, int delta)
{
	if (!project || delta == 0) return false;
	const PlcManager &manager = project->plcManager();
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (int i = 0 ; i < device.modules.size() ; ++i) {
				if (device.modules.at(i).uuid == uuid) {
					const int target = i + delta;
					if (target < 0 || target >= device.modules.size())
						return false;
					return moveModule(project, uuid, device.uuid, target);
				}
			}
	return false;
}

bool PlcEditService::moveChannelBy(QETProject *project, const QUuid &uuid, int delta)
{
	if (!project || delta == 0) return false;
	const PlcManager &manager = project->plcManager();
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				for (int i = 0 ; i < module.channels.size() ; ++i) {
					if (module.channels.at(i).uuid == uuid) {
						const int target = i + delta;
						if (target < 0 || target >= module.channels.size())
							return false;
						return moveChannel(project, uuid, module.uuid, target);
					}
				}
	return false;
}
