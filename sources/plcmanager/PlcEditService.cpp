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

#include "PlcBoundElement.h"
#include "PlcDisplayRenderer.h"
#include "PlcManagerCommand.h"
#include "PlcPlacementCommand.h"
#include "PlcSettings.h"
#include "NameList/nameslist.h"
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "diagram.h"
#include "qetproject.h"

#include <QDomDocument>
#include <QHash>
#include <algorithm>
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

struct PlcModelContext {
	const PlcStation *station = nullptr;
	const PlcDevice *device = nullptr;
	const PlcModule *module = nullptr;
	const PlcChannel *channel = nullptr;
};

PlcModelContext findModelContext(const PlcManager &manager, const QUuid &uuid)
{
	PlcModelContext context;
	for (const PlcStation &station : manager.stations) {
		if (station.uuid == uuid) {
			context.station = &station;
			return context;
		}
		for (const PlcDevice &device : station.devices) {
			if (device.uuid == uuid) {
				context.station = &station;
				context.device = &device;
				return context;
			}
			for (const PlcModule &module : device.modules) {
				if (module.uuid == uuid) {
					context.station = &station;
					context.device = &device;
					context.module = &module;
					return context;
				}
				for (const PlcChannel &channel : module.channels) {
					if (channel.uuid == uuid) {
						context.station = &station;
						context.device = &device;
						context.module = &module;
						context.channel = &channel;
						return context;
					}
				}
			}
		}
	}
	return context;
}

Element *findElementByUuid(Diagram *diagram, const QUuid &uuid)
{
	if (!diagram || !diagram->isLoaded() || uuid.isNull())
		return nullptr;
	for (Element *element : diagram->elements())
		if (element && element->uuid() == uuid)
			return element;
	return nullptr;
}

void setError(QString *error, const QString &message)
{
	if (error)
		*error = message;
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

QUuid PlcEditService::placeDisplay(QETProject *project, const QUuid &model_uuid,
								   const PlcDisplayTemplate &display_template,
								   Diagram *folio, const QPointF &position,
								   QString *error)
{
	setError(error, QString());
	if (!project || !folio || folio->project() != project) {
		setError(error, tr("No target folio."));
		return QUuid();
	}
	if (display_template.isNull()) {
		setError(error, tr("Display template not found."));
		return QUuid();
	}
	const PlcManager &manager = project->plcManager();
	const PlcModelContext context = findModelContext(manager, model_uuid);
	if (!context.station) {
		setError(error, tr("The model object to place was not found."));
		return QUuid();
	}

	const QString kind = display_template.kind;
	if (kind == QLatin1String("module_card")
			|| kind == QLatin1String("table")) {
		if (!context.module) {
			setError(error, tr("Select a module for this display template."));
			return QUuid();
		}
	} else if (kind == QLatin1String("channel_exploded")) {
		if (!context.channel || !context.module) {
			setError(error, tr("Select a channel for this display template."));
			return QUuid();
		}
	} else if (kind == QLatin1String("rack_overview")) {
		if (!context.device) {
			setError(error, tr("Select a device for this display template."));
			return QUuid();
		}
	} else if (kind != QLatin1String("summary")) {
		setError(error, tr("Unknown display template kind."));
		return QUuid();
	}
	const QUuid placement_uuid = QUuid::createUuid();
	const QUuid definition_uuid = QUuid::createUuidV5(
				placement_uuid, QByteArrayLiteral("definition"));
	const QDomDocument definition_document =
			PlcDisplayRenderer::definitionForModel(
				manager, model_uuid, kind, display_template, definition_uuid);
	const QDomElement definition = definition_document.documentElement();
	if (definition.isNull()) {
		setError(error, tr("Could not generate the display definition."));
		return QUuid();
	}
	XmlElementCollection *collection = project->embeddedElementCollection();
	if (!collection
			|| !collection->createDir(QStringLiteral("import"),
									 QStringLiteral("plc_displays"), NamesList())) {
		setError(error, tr("Could not prepare the project's embedded collection."));
		return QUuid();
	}
	const QString directory_path = QStringLiteral("import/plc_displays");
	const QString file_name = QStringLiteral("placement_%1.elmt")
			.arg(placement_uuid.toString(QUuid::WithoutBraces)
				 .remove(QLatin1Char('-')));
	const QString path = directory_path + QLatin1Char('/') + file_name;
	const bool stored = collection->element(path).isNull()
			? collection->addElementDefinition(directory_path, file_name, definition)
			: collection->replaceElementDefinition(path, definition);
	if (!stored) {
		setError(error, tr("Could not store the display definition."));
		return QUuid();
	}

	const ElementsLocation location(QStringLiteral("embed://") + path, project);
	int state = 0;
	auto *bound = new PlcBoundElement(location, model_uuid, nullptr, &state);
	if (state != 0 || !bound) {
		delete bound;
		setError(error, tr("Could not create the display element."));
		return QUuid();
	}
	bound->setPlacementBinding(placement_uuid, model_uuid,
							   display_template.uuid, kind, model_uuid);

	PlcPlacement placement;
	placement.uuid = placement_uuid;
	placement.model_uuid = model_uuid;
	placement.template_uuid = display_template.uuid;
	placement.template_id = display_template.id;
	placement.template_version = display_template.version;
	placement.folio_uuid = folio->uuid();
	placement.x = position.x();
	placement.y = position.y();
	placement.role = kind;
	placement.element_uuid = bound->uuid();

	PlcManager before = manager;
	PlcManager after = before;
	after.placements.append(placement);
	project->undoStack()->push(new PlcPlacementCommand(
			project, folio, bound, position, position, before, after,
			tr("Place PLC display"), false, true));
	return placement_uuid;
}

bool PlcEditService::removePlacement(QETProject *project, const QUuid &placement_uuid)
{
	if (!project)
		return false;
	const PlcManager &manager = project->plcManager();
	int index = -1;
	for (int i = 0 ; i < manager.placements.size() ; ++i)
		if (manager.placements.at(i).uuid == placement_uuid) {
			index = i;
			break;
		}
	if (index < 0)
		return false;
	const PlcPlacement placement = manager.placements.at(index);
	Diagram *diagram = placement.folio_uuid.isNull()
			? nullptr : project->diagramByUuid(placement.folio_uuid);
	auto *bound = dynamic_cast<PlcBoundElement *>(
				findElementByUuid(diagram, placement.element_uuid));
	PlcManager before = manager;
	PlcManager after = before;
	after.placements.removeAt(index);
	const QPointF position(placement.x.value_or(0.0), placement.y.value_or(0.0));
	project->undoStack()->push(new PlcPlacementCommand(
			project, diagram, bound, position, position, before, after,
			tr("Remove PLC display"), true, false));
	return true;
}

bool PlcEditService::movePlacement(QETProject *project, const QUuid &placement_uuid,
								   const QPointF &position)
{
	if (!project)
		return false;
	const PlcManager &manager = project->plcManager();
	int index = -1;
	for (int i = 0 ; i < manager.placements.size() ; ++i)
		if (manager.placements.at(i).uuid == placement_uuid) {
			index = i;
			break;
		}
	if (index < 0)
		return false;
	const PlcPlacement placement = manager.placements.at(index);
	const QPointF before_position(
				placement.x.value_or(0.0), placement.y.value_or(0.0));
	if (before_position == position)
		return false;
	Diagram *diagram = placement.folio_uuid.isNull()
			? nullptr : project->diagramByUuid(placement.folio_uuid);
	auto *bound = dynamic_cast<PlcBoundElement *>(
				findElementByUuid(diagram, placement.element_uuid));
	PlcManager before = manager;
	PlcManager after = before;
	after.placements[index].x = position.x();
	after.placements[index].y = position.y();
	project->undoStack()->push(new PlcPlacementCommand(
			project, diagram, bound, before_position, position, before, after,
			tr("Move PLC display"), true, true));
	return true;
}

QList<QUuid> PlcEditService::placeChannelSequence(
		QETProject *project, const QUuid &module_uuid,
		const QList<QUuid> &channel_uuids,
		const PlcDisplayTemplate &display_template,
		Diagram *folio, const QPointF &start,
		int columns, const QPointF &spacing,
		QString *error)
{
	setError(error, QString());
	if (!project || !folio || folio->project() != project) {
		setError(error, tr("No target folio."));
		return {};
	}
	if (display_template.isNull()
			|| display_template.kind != QLatin1String("channel_exploded")) {
		setError(error, tr("Select a channel display template."));
		return {};
	}
	const PlcModule *module = project->plcManager().module(module_uuid);
	if (!module) {
		setError(error, tr("Select a module first."));
		return {};
	}
	QSet<QUuid> module_channels;
	for (const PlcChannel &channel : module->channels)
		module_channels.insert(channel.uuid);
	QList<QUuid> unique_channels;
	for (const QUuid &channel_uuid : channel_uuids) {
		if (!module_channels.contains(channel_uuid)) {
			setError(error, tr("The selected channel does not belong to the module."));
			return {};
		}
		if (!unique_channels.contains(channel_uuid))
			unique_channels << channel_uuid;
	}
	if (unique_channels.isEmpty()) {
		setError(error, tr("Select at least one channel."));
		return {};
	}
	columns = qMax(1, columns);
	if (spacing.x() <= 0.0 || spacing.y() <= 0.0) {
		setError(error, tr("The spacing must be greater than zero."));
		return {};
	}

	const int undo_index = project->undoStack()->index();
	project->undoStack()->beginMacro(tr("Distribute PLC displays"));
	QList<QUuid> placement_uuids;
	for (int i = 0 ; i < unique_channels.size() ; ++i) {
		const QPointF position(
					start.x() + (i % columns) * spacing.x(),
					start.y() + (i / columns) * spacing.y());
		QString place_error;
		const QUuid placement_uuid = placeDisplay(
					project, unique_channels.at(i), display_template,
					folio, position, &place_error);
		if (placement_uuid.isNull()) {
			setError(error, place_error);
			break;
		}
		placement_uuids << placement_uuid;
	}
	project->undoStack()->endMacro();
	if (placement_uuids.size() != unique_channels.size()) {
		if (!error || error->isEmpty())
			setError(error, tr("Could not place all channels."));
		if (project->undoStack()->index() > undo_index)
			project->undoStack()->undo();
		return {};
	}
	return placement_uuids;
}

namespace {

QString addressSchemeForDevice(QETProject *project, const PlcManager &manager,
							   const PlcDevice &device)
{
	for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
		if (scheme.device_uuid == device.uuid
				&& !scheme.scheme_id.trimmed().isEmpty())
			return scheme.scheme_id.trimmed();
	if (!device.address_owner_uuid.isNull()) {
		for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
			if (scheme.device_uuid == device.address_owner_uuid
					&& !scheme.scheme_id.trimmed().isEmpty())
				return scheme.scheme_id.trimmed();
	}
	return PlcSettings::defaultScheme(project);
}

QUuid addressOwnerUuid(const PlcManager &manager, const PlcDevice &device)
{
	if (!device.address_owner_uuid.isNull()
			&& manager.device(device.address_owner_uuid))
		return device.address_owner_uuid;
	return device.uuid;
}

QSet<QUuid> channelUuidSet(const PlcManager &manager,
						   const QList<QUuid> &channel_uuids)
{
	QSet<QUuid> result;
	if (channel_uuids.isEmpty()) {
		for (const PlcStation &station : manager.stations)
			for (const PlcDevice &device : station.devices)
				for (const PlcModule &module : device.modules)
					for (const PlcChannel &channel : module.channels)
						result.insert(channel.uuid);
		return result;
	}
	for (const QUuid &uuid : channel_uuids)
		if (const PlcChannel *channel = manager.channel(uuid))
			result.insert(channel->uuid);
	return result;
}

QString addressKey(const QUuid &owner_uuid, PlcAddressArea area)
{
	return owner_uuid.toString() + QLatin1Char('/')
			+ QString::number(static_cast<int>(area));
}

int findFreeAddressOffset(const QList<QPair<int, int>> &used_ranges,
						  int start_offset, int length_bits,
						  PlcAddressAllocationMode mode)
{
	QList<QPair<int, int>> ranges = used_ranges;
	std::sort(ranges.begin(), ranges.end(),
			  [](const QPair<int, int> &a, const QPair<int, int> &b) {
		return a.first < b.first;
	});
	int candidate = PlcAddressing::alignOffset(start_offset, length_bits);
	if (mode == PlcAddressAllocationMode::Append) {
		int highest_end = candidate;
		for (const auto &range : ranges)
			highest_end = qMax(highest_end, range.second);
		return PlcAddressing::alignOffset(highest_end, length_bits);
	}
	for (const auto &range : ranges) {
		if (range.second <= candidate)
			continue;
		if (range.first >= candidate + length_bits)
			break;
		candidate = PlcAddressing::alignOffset(range.second, length_bits);
	}
	return candidate;
}

int schemeStartOffset(const PlcManager &manager, const PlcDevice &device,
					  const QUuid &owner_uuid, PlcAddressArea area,
					  const QString &scheme_id)
{
	const PlcAddressSchemeConfig *config = nullptr;
	for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
		if (scheme.device_uuid == device.uuid) {
			config = &scheme;
			break;
		}
	if (!config) {
		for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
			if (scheme.device_uuid == owner_uuid) {
				config = &scheme;
				break;
			}
	}
	if (!config || config->start_address.trimmed().isEmpty())
		return 0;
	const PlcStructuredAddress start =
			PlcAddressing::parse(config->start_address, scheme_id);
	if (start.valid && start.area == area)
		return start.offset_bits;
	return 0;
}

} // namespace

QList<PlcAddressProposal> PlcEditService::previewAutoAddress(
		QETProject *project, const QList<QUuid> &channel_uuids,
		bool only_empty, PlcAddressAllocationMode mode, QString *error,
		const QString &scheme_override)
{
	setError(error, QString());
	if (!project) {
		setError(error, tr("No project."));
		return {};
	}
	const QString override_scheme = scheme_override.trimmed();
	if (!override_scheme.isEmpty()
			&& !PlcAddressing::isSupportedScheme(override_scheme)) {
		setError(error, tr("Unknown address scheme '%1'.").arg(override_scheme));
		return {};
	}
	const PlcManager &manager = project->plcManager();
	if (!channel_uuids.isEmpty()) {
		for (const QUuid &uuid : channel_uuids) {
			if (!manager.channel(uuid)) {
				setError(error, tr("Channel not found."));
				return {};
			}
		}
	}
	const QSet<QUuid> targets = channelUuidSet(manager, channel_uuids);
	if (targets.isEmpty())
		return {};

	const auto is_reassigned = [&targets, only_empty](const PlcChannel &channel) {
		return targets.contains(channel.uuid)
				&& (!only_empty || channel.address.trimmed().isEmpty());
	};

	QHash<QString, QList<QPair<int, int>>> used;
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			const QString scheme_id = override_scheme.isEmpty()
					? addressSchemeForDevice(project, manager, device) : override_scheme;
			if (!PlcAddressing::isSupportedScheme(scheme_id)) {
				setError(error, tr("Unknown address scheme '%1'.").arg(scheme_id));
				return {};
			}
			const QUuid owner_uuid = addressOwnerUuid(manager, device);
			for (const PlcModule &module : device.modules) {
				for (const PlcChannel &channel : module.channels) {
					if (is_reassigned(channel))
						continue;
					const PlcStructuredAddress parsed = PlcAddressing::parse(
								channel.address, scheme_id);
					if (!parsed.valid)
						continue;
					used[addressKey(owner_uuid, parsed.area)].append(
							{qMakePair(parsed.offset_bits,
									   parsed.offset_bits + parsed.length_bits)});
				}
			}
		}
	}

	QList<PlcAddressProposal> proposals;
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			const QString scheme_id = override_scheme.isEmpty()
					? addressSchemeForDevice(project, manager, device) : override_scheme;
			if (!PlcAddressing::isSupportedScheme(scheme_id)) {
				setError(error, tr("Unknown address scheme '%1'.").arg(scheme_id));
				return {};
			}
			const QUuid owner_uuid = addressOwnerUuid(manager, device);
			for (const PlcModule &module : device.modules) {
				for (const PlcChannel &channel : module.channels) {
					if (!is_reassigned(channel))
						continue;
					const PlcAddressArea area =
							PlcAddressing::areaForChannel(channel);
					if (area == PlcAddressArea::Unknown) {
						setError(error, tr("Channel %1 has no input/output type.")
									.arg(channel.number));
						return {};
					}
					const int length_bits =
							PlcAddressing::lengthBitsForChannel(channel);
					if (length_bits != 1 && length_bits != 8
							&& length_bits != 16 && length_bits != 32) {
						setError(error, tr("Channel %1 has unsupported width %2 bits.")
									.arg(channel.number).arg(length_bits));
						return {};
					}
					const QString key = addressKey(owner_uuid, area);
					const int start = schemeStartOffset(
								manager, device, owner_uuid, area, scheme_id);
					const int chosen = findFreeAddressOffset(
								used.value(key), start, length_bits, mode);
					PlcStructuredAddress address;
					QString address_error;
					if (!PlcAddressing::fromBits(area, chosen, length_bits,
												 scheme_id, &address,
												 &address_error)) {
						setError(error, address_error);
						return {};
					}
					used[key].append({qMakePair(chosen, chosen + length_bits)});
					PlcAddressProposal proposal;
					proposal.channel_uuid = channel.uuid;
					proposal.address = address.raw;
					proposal.address_offset = chosen;
					proposal.address_length = length_bits;
					proposals << proposal;
				}
			}
		}
	}
	return proposals;
}

bool PlcEditService::autoAddressChannels(
		QETProject *project, const QList<QUuid> &channel_uuids,
		bool only_empty, PlcAddressAllocationMode mode, QString *error,
		const QString &scheme_override)
{
	const QList<PlcAddressProposal> proposals = previewAutoAddress(
				project, channel_uuids, only_empty, mode, error, scheme_override);
	if (proposals.isEmpty())
		return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	bool changed = false;
	for (const PlcAddressProposal &proposal : proposals) {
		ChannelLocation location = findChannel(after, proposal.channel_uuid);
		if (!location.channel)
			continue;
		if (location.channel->address == proposal.address
				&& location.channel->address_offset == proposal.address_offset
				&& location.channel->address_length == proposal.address_length)
			continue;
		location.channel->address = proposal.address;
		location.channel->address_offset = proposal.address_offset;
		location.channel->address_length = proposal.address_length;
		changed = true;
	}
	if (!changed)
		return false;
	return pushChange(project, before, after, tr("Auto-address channels"));
}

QList<PlcTagProposal> PlcEditService::previewTags(
		QETProject *project, const QList<QUuid> &channel_uuids,
		bool overwrite_existing, QString *error)
{
	setError(error, QString());
	if (!project) {
		setError(error, tr("No project."));
		return {};
	}
	const PlcManager &manager = project->plcManager();
	if (!channel_uuids.isEmpty()) {
		for (const QUuid &uuid : channel_uuids) {
			if (!manager.channel(uuid)) {
				setError(error, tr("Channel not found."));
				return {};
			}
		}
	}
	const QSet<QUuid> targets = channelUuidSet(manager, channel_uuids);
	if (targets.isEmpty())
		return {};

	QSet<QString> used_tags;
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels) {
					const bool will_change = targets.contains(channel.uuid)
							&& (overwrite_existing
								|| channel.tag.trimmed().isEmpty());
					if (!will_change && !channel.tag.trimmed().isEmpty())
						used_tags.insert(channel.tag.trimmed());
				}

	QList<PlcTagProposal> proposals;
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			for (const PlcModule &module : device.modules) {
				for (const PlcChannel &channel : module.channels) {
					if (!targets.contains(channel.uuid))
						continue;
					if (!overwrite_existing
							&& !channel.tag.trimmed().isEmpty())
						continue;
					const QString fallback = tr("Channel_%1").arg(channel.number);
					const QString tag = PlcAddressing::suggestTag(
								channel.function_text, fallback, used_tags);
					used_tags.insert(tag);
					PlcTagProposal proposal;
					proposal.channel_uuid = channel.uuid;
					proposal.current_tag = channel.tag;
					proposal.proposed_tag = tag;
					proposals << proposal;
				}
			}
		}
	}
	return proposals;
}

bool PlcEditService::generateTags(
		QETProject *project, const QList<QUuid> &channel_uuids,
		bool overwrite_existing, QString *error)
{
	const QList<PlcTagProposal> proposals = previewTags(
				project, channel_uuids, overwrite_existing, error);
	if (proposals.isEmpty())
		return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	bool changed = false;
	for (const PlcTagProposal &proposal : proposals) {
		ChannelLocation location = findChannel(after, proposal.channel_uuid);
		if (!location.channel || location.channel->tag == proposal.proposed_tag)
			continue;
		location.channel->tag = proposal.proposed_tag;
		changed = true;
	}
	if (!changed)
		return false;
	return pushChange(project, before, after, tr("Generate tags"));
}

bool PlcEditService::applyAddressing(
		QETProject *project, const QList<QUuid> &channel_uuids,
		bool only_empty, PlcAddressAllocationMode mode,
		bool generate_tags, QString *error, const QString &scheme_override)
{
	setError(error, QString());
	QString preview_error;
	const QList<PlcAddressProposal> addresses = previewAutoAddress(
				project, channel_uuids, only_empty, mode, &preview_error,
				scheme_override);
	if (!preview_error.isEmpty()) {
		setError(error, preview_error);
		return false;
	}
	QList<PlcTagProposal> tags;
	if (generate_tags) {
		tags = previewTags(project, channel_uuids, !only_empty, &preview_error);
		if (!preview_error.isEmpty()) {
			setError(error, preview_error);
			return false;
		}
	}
	if (addresses.isEmpty() && tags.isEmpty())
		return false;
	const PlcManager before = project->plcManager();
	PlcManager after = before;
	bool addresses_changed = false;
	for (const PlcAddressProposal &proposal : addresses) {
		ChannelLocation location = findChannel(after, proposal.channel_uuid);
		if (!location.channel)
			continue;
		if (location.channel->address == proposal.address
				&& location.channel->address_offset == proposal.address_offset
				&& location.channel->address_length == proposal.address_length)
			continue;
		location.channel->address = proposal.address;
		location.channel->address_offset = proposal.address_offset;
		location.channel->address_length = proposal.address_length;
		addresses_changed = true;
	}
	bool tags_changed = false;
	for (const PlcTagProposal &proposal : tags) {
		ChannelLocation location = findChannel(after, proposal.channel_uuid);
		if (!location.channel || location.channel->tag == proposal.proposed_tag)
			continue;
		location.channel->tag = proposal.proposed_tag;
		tags_changed = true;
	}
	if (!addresses_changed && !tags_changed)
		return false;
	const QString text = addresses_changed && tags_changed
			? tr("Auto-address and tag channels")
			: addresses_changed ? tr("Auto-address channels")
			: tr("Generate tags");
	return pushChange(project, before, after, text);
}
