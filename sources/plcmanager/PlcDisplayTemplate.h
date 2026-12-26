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
#ifndef PLCDISPLAYTEMPLATE_H
#define PLCDISPLAYTEMPLATE_H

#include <QDomDocument>
#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QUuid>

/**
	One declarative binding of a display template: a target slot (title,
	subtitle, row, line), a placeholder pattern such as "%{channel.tag}",
	optional prefix/suffix/separator/format/empty text and a truthy
	condition (itself a placeholder pattern). There is no script language.
*/
struct PlcDisplayTemplateBinding
{
	QString target;
	QString source;
	QString separator;
	QString prefix;
	QString suffix;
	QString format;
	QString empty_text;
	QString condition;
	bool omit_if_empty = true;

	bool operator==(const PlcDisplayTemplateBinding &other) const;
	bool operator!=(const PlcDisplayTemplateBinding &other) const
	{return !(*this == other);}
};

/**
	A versioned, declarative PLC display template (.qetplcdisp). It holds
	parameters and field bindings for one semantic display kind: table,
	module_card, rack_overview, channel_exploded or summary.
*/
struct PlcDisplayTemplate
{
	QUuid uuid;
	QString id;
	int version = 1;
	QString kind;
	QString name;
	QString comment;
	QMap<QString, QString> parameters;
	QList<PlcDisplayTemplateBinding> bindings;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	bool isNull() const {return uuid.isNull();}
	PlcDisplayTemplate copied(const QString &new_id = QString()) const;
	QString parameter(const QString &key, const QString &fallback = QString()) const;
	int intParameter(const QString &key, int fallback) const;
	bool boolParameter(const QString &key, bool fallback) const;
	QList<PlcDisplayTemplateBinding> bindingsFor(const QString &target) const;
	QDomElement toXml(QDomDocument &document) const;
	static PlcDisplayTemplate fromXml(const QDomElement &element,
									  QString *error = nullptr);
	bool writeToFile(const QString &path, QString *error = nullptr) const;
	static PlcDisplayTemplate readFromFile(const QString &path,
										   QString *error = nullptr);
	bool operator==(const PlcDisplayTemplate &other) const;
	bool operator!=(const PlcDisplayTemplate &other) const {return !(*this == other);}

	static QStringList kinds();
	static QList<PlcDisplayTemplate> builtInTemplates();
	static PlcDisplayTemplate builtInTemplate(const QString &kind);
};

/**
	The user's display template library: one .qetplcdisp file per user
	template in QETApp::configDir()/plcdisplays/. Built-in templates stay
	read-only and are listed alongside the loaded user templates.
*/
class PlcDisplayTemplateLibrary
{
	public:
		explicit PlcDisplayTemplateLibrary(const QString &directory = QString());

		static QString defaultDirectory();
		QString directory() const {return m_directory;}
		void setDirectory(const QString &directory);

		bool reload(QStringList *errors = nullptr);
		QStringList errors() const {return m_errors;}
		const QList<PlcDisplayTemplate> &templates() const {return m_templates;}
		QList<PlcDisplayTemplate> allTemplates() const;
		PlcDisplayTemplate find(const QUuid &template_uuid) const;
		PlcDisplayTemplate templateForKind(const QString &kind) const;
		QString pathOf(const QUuid &template_uuid) const;

		bool saveTemplate(const PlcDisplayTemplate &item, QString *error = nullptr);
		bool removeTemplate(const QUuid &template_uuid, QString *error = nullptr);
		bool importTemplate(const QString &path, QString *error = nullptr);
		bool exportTemplate(const QUuid &template_uuid, const QString &path,
							QString *error = nullptr) const;

	private:
		QString m_directory;
		QList<PlcDisplayTemplate> m_templates;
		QHash<QUuid, QString> m_paths;
		QStringList m_errors;
};

#endif // PLCDISPLAYTEMPLATE_H
