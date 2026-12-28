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
#include "PlcMarshalling.h"

#include "PlcManagerCommand.h"
#include "qetproject.h"
#include "TerminalStrip/physicalterminal.h"
#include "TerminalStrip/realterminal.h"
#include "TerminalStrip/terminalstrip.h"

#include <QUndoStack>

namespace {

bool setError(QString *error, const QString &message)
{
	if (error)
		*error = message;
	return false;
}

const PlcChannel *findChannel(const PlcManager &manager, const QUuid &channel_uuid)
{
	return manager.channel(channel_uuid);
}

} // namespace

QString PlcExternalTerminal::displayText() const
{
	QStringList parts;
	if (!strip_name.trimmed().isEmpty())
		parts << strip_name.trimmed();
	QString terminal = label.trimmed();
	if (terminal.isEmpty())
		terminal = terminal_uuid.isNull() ? QString()
										  : terminal_uuid.toString(QUuid::WithoutBraces);
	if (spare && !terminal.isEmpty())
		terminal += QStringLiteral(" [") + PlcMarshalling::tr("spare") + QLatin1Char(']');
	if (!terminal.isEmpty())
		parts << terminal;
	if (!xref.trimmed().isEmpty())
		parts << xref.trimmed();
	return parts.join(QStringLiteral(" / "));
}

QList<PlcExternalTerminal> PlcMarshalling::availableTerminals(QETProject *project)
{
	QList<PlcExternalTerminal> result;
	if (!project)
		return result;
	for (TerminalStrip *strip : project->terminalStrip()) {
		if (!strip)
			continue;
		for (const QSharedPointer<RealTerminal> &real : strip->realTerminals()) {
			if (!real)
				continue;
			PlcExternalTerminal entry;
			entry.strip_uuid = strip->uuid();
			entry.strip_name = strip->name();
			entry.element_uuid = real->elementUuid();
			entry.terminal_uuid = real->physicalTerminal()
					? real->physicalTerminal()->uuid() : entry.element_uuid;
			entry.label = real->label();
			entry.xref = real->Xref();
			entry.spare = real->isSpare();
			result << entry;
		}
	}
	return result;
}

QList<PlcTerminalRef> PlcMarshalling::refsForChannel(
		QETProject *project, const QUuid &channel_uuid)
{
	QList<PlcTerminalRef> result;
	if (!project || channel_uuid.isNull())
		return result;
	for (const PlcTerminalRef &ref : project->plcManager().terminal_refs)
		if (ref.channel_uuid == channel_uuid)
			result << ref;
	return result;
}

QUuid PlcMarshalling::addRef(QETProject *project, PlcTerminalRef ref,
							  QString *error)
{
	if (error)
		error->clear();
	if (!project) {
		setError(error, tr("No project."));
		return QUuid();
	}
	const PlcManager &manager = project->plcManager();
	if (manager.channel(ref.channel_uuid) == nullptr) {
		setError(error, tr("The PLC channel does not exist."));
		return QUuid();
	}
	if (ref.uuid.isNull())
		ref.uuid = QUuid::createUuid();
	if (ref.role.trimmed().isEmpty())
		ref.role = QStringLiteral("marshalling");
	for (const PlcTerminalRef &existing : manager.terminal_refs) {
		if (ref.uuid == existing.uuid) {
			ref.uuid = QUuid::createUuid();
			break;
		}
	}
	for (const PlcTerminalRef &existing : manager.terminal_refs) {
		if (existing.channel_uuid == ref.channel_uuid
				&& existing.strip_uuid == ref.strip_uuid
				&& existing.terminal_uuid == ref.terminal_uuid
				&& existing.element_uuid == ref.element_uuid
				&& existing.role == ref.role
				&& existing.comment == ref.comment)
			return existing.uuid;
	}
	PlcManager before = manager;
	PlcManager after = before;
	after.terminal_refs.append(ref);
	project->undoStack()->push(new PlcManagerCommand(
			project, before, after, tr("Assign PLC terminal")));
	return ref.uuid;
}

bool PlcMarshalling::updateRef(QETProject *project, const PlcTerminalRef &ref,
							   QString *error)
{
	if (error)
		error->clear();
	if (!project) {
		setError(error, tr("No project."));
		return false;
	}
	const PlcManager &manager = project->plcManager();
	if (manager.channel(ref.channel_uuid) == nullptr) {
		setError(error, tr("The PLC channel does not exist."));
		return false;
	}
	int index = -1;
	for (int i = 0 ; i < manager.terminal_refs.size() ; ++i)
		if (manager.terminal_refs.at(i).uuid == ref.uuid) {
			index = i;
			break;
		}
	if (index < 0) {
		setError(error, tr("The PLC terminal assignment does not exist."));
		return false;
	}
	if (manager.terminal_refs.at(index) == ref)
		return true;
	PlcManager before = manager;
	PlcManager after = before;
	PlcTerminalRef updated = ref;
	if (updated.role.trimmed().isEmpty())
		updated.role = QStringLiteral("marshalling");
	after.terminal_refs[index] = updated;
	project->undoStack()->push(new PlcManagerCommand(
			project, before, after, tr("Edit PLC terminal assignment")));
	return true;
}

bool PlcMarshalling::removeRef(QETProject *project, const QUuid &ref_uuid,
							   QString *error)
{
	if (error)
		error->clear();
	if (!project) {
		setError(error, tr("No project."));
		return false;
	}
	const PlcManager &manager = project->plcManager();
	int index = -1;
	for (int i = 0 ; i < manager.terminal_refs.size() ; ++i)
		if (manager.terminal_refs.at(i).uuid == ref_uuid) {
			index = i;
			break;
		}
	if (index < 0) {
		setError(error, tr("The PLC terminal assignment does not exist."));
		return false;
	}
	PlcManager before = manager;
	PlcManager after = before;
	after.terminal_refs.removeAt(index);
	project->undoStack()->push(new PlcManagerCommand(
			project, before, after, tr("Remove PLC terminal assignment")));
	return true;
}

QString PlcMarshalling::channelLabel(QETProject *project, const QUuid &channel_uuid)
{
	if (!project)
		return channel_uuid.toString();
	const PlcManager &manager = project->plcManager();
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			for (const PlcModule &module : device.modules) {
				for (const PlcChannel &channel : module.channels) {
					if (channel.uuid != channel_uuid)
						continue;
					QStringList parts;
					parts << device.effectiveLabel();
					const QString module_name = module.name.trimmed().isEmpty()
							? module.position.trimmed() : module.name.trimmed();
					if (!module_name.isEmpty())
						parts << module_name;
					parts << tr("Channel %1").arg(channel.number);
					if (!channel.tag.trimmed().isEmpty())
						parts << QStringLiteral("(%1)").arg(channel.tag.trimmed());
					return parts.join(QStringLiteral(" / "));
				}
			}
		}
	}
	return channel_uuid.toString();
}
