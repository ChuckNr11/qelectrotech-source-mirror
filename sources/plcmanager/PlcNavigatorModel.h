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
#ifndef PLCNAVIGATORMODEL_H
#define PLCNAVIGATORMODEL_H

#include "PlcModel.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QUuid>

enum class PlcNavigatorFilter {
	All,
	Inputs,
	Outputs,
	Analog,
	Digital,
	Unaddressed,
	WithIssues
};

enum class PlcNavigatorIssueKind {
	MissingAddress,
	MissingTag,
	DuplicateAddress,
	DuplicateTag,
	DuplicateTagOtherOwner,
	OrphanPlacement
};

struct PlcNavigatorIssue
{
	PlcNavigatorIssueKind kind = PlcNavigatorIssueKind::MissingAddress;
	QUuid object_uuid;
	QUuid related_uuid;
	int channel_number = 0;
	QString detail;
	bool operator==(const PlcNavigatorIssue &other) const
	{
		return kind == other.kind && object_uuid == other.object_uuid
				&& related_uuid == other.related_uuid
				&& channel_number == other.channel_number && detail == other.detail;
	}
};

struct PlcNavigatorChannelInfo
{
	QUuid station_uuid;
	QUuid device_uuid;
	QUuid module_uuid;
	QUuid channel_uuid;
	QString station_name;
	QString device_name;
	QString module_name;
	QString module_position;
	QString station_plant;
	QString station_location;
	QString station_higher_plant;
	QString station_higher_location;
	QString device_label;
	QString module_label;
	QString terminal;
	PlcChannel channel;
	QSet<PlcNavigatorIssueKind> issue_kinds;
	QString search_text;

	bool hasIssues() const {return !issue_kinds.isEmpty();}
};

enum class PlcTreeNodeKind {
	Station = 0,
	Device = 1,
	Module = 2,
	Channel = 3
};

enum class PlcTreeField {
	Name,
	Label,
	Plant,
	Location,
	HigherPlant,
	HigherLocation,
	ReferenceDesignation,
	Kind,
	Manufacturer,
	Type,
	OrderNumber,
	Position,
	Catalog,
	Comment,
	Address,
	Tag,
	Function,
	Direction,
	SignalKind,
	DataType,
	Number,
	Module,
	Device,
	Station,
	Status,
	Terminal,
	Terminals
};

struct PlcTreeFieldContext
{
	const PlcStation *station = nullptr;
	const PlcDevice *device = nullptr;
	const PlcModule *module = nullptr;
	const PlcNavigatorChannelInfo *channel = nullptr;
};

/**
	Per-node configuration of the Navigator tree's two property columns,
	persisted in QSettings, and the shrink order for the tree columns:
	Status first, then Details, PLC structure last.
*/
struct PlcTreeColumnConfig
{
	QList<PlcTreeField> structure[4];
	QList<PlcTreeField> details[4];

	static PlcTreeColumnConfig defaults();
	static PlcTreeColumnConfig load();
	void save() const;
	const QList<PlcTreeField> &fields(PlcTreeNodeKind kind, bool details) const;
	QList<PlcTreeField> &fieldsRef(PlcTreeNodeKind kind, bool details);

	static QList<PlcTreeField> availableFields(PlcTreeNodeKind kind);
	static QString fieldLabel(PlcTreeField field);
	static QString fieldValue(PlcTreeNodeKind kind, PlcTreeField field,
							  const PlcTreeFieldContext &context);
	static QList<int> fitWidths(const QList<int> &preferred, int available);
};

/**
	The display data of the PLC Navigator: channels with their hierarchy
	context, issues found in the model and the filter/search over them.
	It reads the model and keeps no project pointers.
*/
class PlcNavigatorQuery
{
	public:
		PlcNavigatorQuery() = default;
		explicit PlcNavigatorQuery(const PlcManager &manager);

		QList<PlcNavigatorChannelInfo> channels(
				PlcNavigatorFilter filter = PlcNavigatorFilter::All,
				const QString &search = QString(),
				const QUuid &scope_uuid = QUuid()) const;
		const QList<PlcNavigatorChannelInfo> &allChannels() const {return m_channels;}
		QSet<PlcNavigatorIssueKind> issuesForChannel(const QUuid &channel_uuid) const;
		const QList<PlcNavigatorIssue> &issues() const {return m_issues;}
		int warningCount() const {return m_issues.size();}
		int orphanPlacementCount() const {return m_orphan_placements;}
		bool containsModelObject(const QUuid &uuid) const
		{return m_model_uuids.contains(uuid);}
		bool isEmpty() const {return m_channels.isEmpty() && m_model_uuids.isEmpty()
					&& m_issues.isEmpty();}

	private:
		QList<PlcNavigatorChannelInfo> m_channels;
		QList<PlcNavigatorIssue> m_issues;
		QHash<QUuid, QSet<PlcNavigatorIssueKind>> m_channel_issues;
		QSet<QUuid> m_model_uuids;
		int m_orphan_placements = 0;
};

#endif // PLCNAVIGATORMODEL_H
