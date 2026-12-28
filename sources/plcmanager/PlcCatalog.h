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
#ifndef PLCCATALOG_H
#define PLCCATALOG_H

#include "PlcModel.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUuid>

#include <optional>

/**
	One channel template of a catalog module: its number, direction,
	signal kind, data type, address width in bits and terminal description.
	When a module is taken from the catalog, these become the project
	module's channels and stay there as a snapshot.
*/
struct PlcCatalogChannelTemplate
{
	QUuid uuid;
	int number = 0;
	QString io_type;
	QString signal_kind;
	QString data_type;
	int address_width = 0;
	QString terminal;
	QUuid terminal_uuid;
	QString comment;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	PlcCatalogChannelTemplate copied() const;
	bool operator==(const PlcCatalogChannelTemplate &other) const;
	bool operator!=(const PlcCatalogChannelTemplate &other) const
	{return !(*this == other);}
};

/// A power, bus or terminal connection described by a catalog module.
struct PlcCatalogConnection
{
	QUuid uuid;
	QString id;
	QString kind;
	QString name;
	QString description;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	PlcCatalogConnection copied() const;
	bool operator==(const PlcCatalogConnection &other) const;
	bool operator!=(const PlcCatalogConnection &other) const
	{return !(*this == other);}
};

/// The display template a catalog module recommends for a display kind.
struct PlcCatalogTemplateRecommendation
{
	QUuid uuid;
	QString display_kind;
	QString template_id;
	std::optional<int> template_version;
	QString comment;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	PlcCatalogTemplateRecommendation copied() const;
	bool operator==(const PlcCatalogTemplateRecommendation &other) const;
	bool operator!=(const PlcCatalogTemplateRecommendation &other) const
	{return !(*this == other);}
};

class PlcCatalog;

/// A CPU / device template in a catalog with its physical terminals.
struct PlcCatalogDevice
{
	QUuid uuid;
	QString kind;
	QString name;
	QString manufacturer;
	QString type;
	QString order_number;
	QString comment;
	QList<PlcTerminal> terminals;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	PlcCatalogDevice copied() const;
	PlcDevice instantiate(const PlcCatalog &catalog,
						  const QUuid &new_uuid = QUuid()) const;
	bool operator==(const PlcCatalogDevice &other) const;
	bool operator!=(const PlcCatalogDevice &other) const
	{return !(*this == other);}
};

/**
	One catalog module: its identity and engineering fields, terminal
	templates, channel templates, connections and recommended display
	templates. It is not a project module; instantiate() copies it into a
	project module with a fresh uuid and the catalog reference plus snapshot
	fields.
*/
class PlcCatalog;

struct PlcCatalogModule
{
	QUuid uuid;
	QString name;
	QString manufacturer;
	QString type;
	QString order_number;
	QString comment;
	QString device_type_ref;
	QString article_ref;
	QList<PlcTerminal> terminals;
	QList<PlcCatalogChannelTemplate> channels;
	QList<PlcCatalogConnection> connections;
	QList<PlcCatalogTemplateRecommendation> templates;
	QMap<QString, QString> unknown_attributes;
	QStringList unknown_children;

	PlcCatalogModule copied() const;
	const PlcCatalogTemplateRecommendation *recommendedTemplate(
			const QString &display_kind) const;
		/// A project module with a fresh uuid (or @p new_uuid), the catalog
		/// reference and a snapshot of this module's fields and channels
	PlcModule instantiate(const PlcCatalog &catalog,
						  const QUuid &new_uuid = QUuid()) const;
		/// Human-readable fields where @p module differs from this catalog
		/// module; empty when they agree
	QStringList differences(const PlcModule &module) const;
	bool operator==(const PlcCatalogModule &other) const;
	bool operator!=(const PlcCatalogModule &other) const
	{return !(*this == other);}
};

/**
	A module catalog file (.qetplc): one manufacturer/series catalog with
	its modules. XML round-trips preserve unknown attributes and children.
*/
class PlcCatalog
{
	public:
		int version = 1;
		QUuid uuid;
		QString name;
		QString manufacturer;
		QString series;
		QString comment;
		QList<PlcCatalogDevice> devices;
		QList<PlcCatalogModule> modules;
		QMap<QString, QString> unknown_attributes;
		QStringList unknown_children;

		bool isNull() const {return uuid.isNull();}
		bool operator==(const PlcCatalog &other) const;
		bool operator!=(const PlcCatalog &other) const {return !(*this == other);}

		const PlcCatalogDevice *device(const QUuid &device_uuid) const;
		const PlcCatalogDevice *deviceByOrderNumber(const QString &order_number) const;
		PlcDevice instantiateDevice(const QUuid &device_uuid,
									const QUuid &new_uuid = QUuid()) const;
		const PlcCatalogModule *module(const QUuid &module_uuid) const;
		const PlcCatalogModule *moduleByOrderNumber(const QString &order_number) const;
		PlcModule instantiateModule(const QUuid &module_uuid,
									const QUuid &new_uuid = QUuid()) const;

		QDomElement toXml(QDomDocument &document) const;
		static PlcCatalog fromXml(const QDomElement &element,
								  QString *error = nullptr);
		bool writeToFile(const QString &path, QString *error = nullptr) const;
		static PlcCatalog readFromFile(const QString &path,
									   QString *error = nullptr);
			/// Deep copy with fresh uuids for the catalog, modules and
			/// their templates, connections and recommendations
		PlcCatalog copied() const;

			/// Self-made example catalog for Siemens S7-1500 and ET 200SP:
			/// deterministic uuids, five I/O modules, connections and
			/// recommended display templates
		static PlcCatalog siemensS7Example();
};

/// A module found by PlcCatalogLibrary::search(), with its catalog context.
struct PlcCatalogEntry
{
	QUuid catalog_uuid;
	QString catalog_name;
	QString catalog_manufacturer;
	QString catalog_series;
	int catalog_version = 1;
	PlcCatalogModule module;
};

/**
	The user's PLC module catalogs: one .qetplc file per catalog in
	QETApp::configDir()/plccatalogs/. Files with errors are skipped and
	reported; old files with missing fields stay readable.
*/
class PlcCatalogLibrary
{
	public:
		explicit PlcCatalogLibrary(const QString &directory = QString());

		static QString defaultDirectory();
		QString directory() const {return m_directory;}
		void setDirectory(const QString &directory);

			/// Read every .qetplc of directory(); errors of individual files
			/// are appended to @p errors and do not stop the others
		bool reload(QStringList *errors = nullptr);
		bool load(QStringList *errors = nullptr) {return reload(errors);}
		QStringList errors() const {return m_errors;}
		const QList<PlcCatalog> &catalogs() const {return m_catalogs;}
		const PlcCatalog *catalog(const QUuid &catalog_uuid) const;
		const PlcCatalogModule *module(const QUuid &catalog_uuid,
									   const QUuid &module_uuid) const;
		QString pathOf(const QUuid &catalog_uuid) const;

			/// Search modules of all loaded catalogs; empty @p text returns
			/// all modules, anything else matches case-insensitively in
			/// catalog and module fields
		QList<PlcCatalogEntry> search(const QString &text = QString()) const;

			/// Write @p catalog as <name>.qetplc into the library directory
			/// (atomic) and put it into this library's in-memory list
		bool saveCatalog(const PlcCatalog &catalog, QString *error = nullptr);
			/// Check @p path and copy that catalog into the library
		bool importCatalog(const QString &path, QString *error = nullptr);
			/// Write a loaded catalog to @p path
		bool exportCatalog(const QUuid &catalog_uuid, const QString &path,
						   QString *error = nullptr) const;
			/// Remove a loaded catalog and its .qetplc file from the library
		bool removeCatalog(const QUuid &catalog_uuid,
						   QString *error = nullptr);

	private:
		QString m_directory;
		QList<PlcCatalog> m_catalogs;
		QHash<QUuid, QString> m_paths;
		QStringList m_errors;
};

#endif // PLCCATALOG_H
