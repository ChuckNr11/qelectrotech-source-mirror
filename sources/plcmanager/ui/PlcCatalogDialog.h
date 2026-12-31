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
#ifndef PLCCATALOGDIALOG_H
#define PLCCATALOGDIALOG_H

#include "../PlcCatalog.h"

#include <QDialog>
#include <QList>
#include <QString>
#include <QUuid>

class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTreeWidget;
class QTreeWidgetItem;

/**
	Manager for the user's PLC module catalogs: browse catalogs, modules
	and devices; create, edit, duplicate and delete them; import/export
	.qetplc files and import catalog tables from CSV/XLSX.
*/
class PlcCatalogDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcCatalogDialog(QWidget *parent = nullptr,
								  const QString &directory = QString());

		const QList<PlcCatalog> &catalogs() const {return m_catalogs;}
		QString directory() const;
		bool reload();

		QUuid addCatalog(const QString &name = QString());
		QUuid addModule(const QUuid &catalog_uuid = QUuid());
		QUuid addDevice(const QUuid &catalog_uuid = QUuid());
		bool duplicateSelected();
		bool deleteSelected();
		bool saveAll(QString *error = nullptr);
		bool importCatalogFile(const QString &path, QString *error = nullptr);
		bool exportSelectedCatalog(const QString &path, QString *error = nullptr);
		bool importTableFile(const QString &path,
							 const QString &catalog_name = QString(),
							 QString *error = nullptr);
		bool installExampleCatalog(QString *error = nullptr);

		void selectCatalog(const QUuid &catalog_uuid);
		void selectModule(const QUuid &catalog_uuid, const QUuid &module_uuid);
		void selectDevice(const QUuid &catalog_uuid, const QUuid &device_uuid);
		QUuid selectedCatalogUuid() const {return m_selected_catalog;}
		QUuid selectedObjectUuid() const {return m_selected_object;}
		QString selectedObjectKind() const {return m_selected_kind;}
		QString statusText() const;

		QString selectedName() const;
		void setSelectedName(const QString &name);

	private slots:
		void onSelectionChanged();
		void addCatalogClicked();
		void addModuleClicked();
		void addDeviceClicked();
		void duplicateClicked();
		void deleteClicked();
		void saveClicked();
		void importCatalogClicked();
		void exportCatalogClicked();
		void importTableClicked();
		void installExampleClicked();
		void addChannelRow();
		void removeChannelRow();
		void addTerminalRow();
		void removeTerminalRow();

	private:
		PlcCatalog *selectedCatalog();
		const PlcCatalog *selectedCatalog() const;
		PlcCatalogModule *selectedModule();
		PlcCatalogDevice *selectedDevice();
		void selectObject(const QUuid &catalog_uuid, const QUuid &object_uuid,
						  const QString &kind);
		void rebuildTree(const QUuid &select_catalog = QUuid(),
						 const QString &select_kind = QString(),
						 const QUuid &select_object = QUuid());
		void loadEditor();
		void commitEditor();
		void updateButtons();
		void setStatus(const QString &text, bool error = false);
		QString promptCatalogName(const QString &suggested) const;

		QList<PlcCatalogChannelTemplate> editedChannels(
				QTableWidget *table,
				const QList<PlcCatalogChannelTemplate> &originals);

		PlcCatalogLibrary m_library;
		QList<PlcCatalog> m_catalogs;
		QUuid m_selected_catalog;
		QUuid m_selected_object;
		QString m_selected_kind;
		bool m_loading = false;

		QTreeWidget *m_tree = nullptr;
		QLineEdit *m_catalog_name = nullptr;
		QLineEdit *m_catalog_manufacturer = nullptr;
		QLineEdit *m_catalog_series = nullptr;
		QLineEdit *m_catalog_comment = nullptr;
		QLineEdit *m_object_name = nullptr;
		QLineEdit *m_object_kind = nullptr;
		QLineEdit *m_object_manufacturer = nullptr;
		QLineEdit *m_object_type = nullptr;
		QLineEdit *m_object_order = nullptr;
		QLineEdit *m_object_comment = nullptr;
		QLabel *m_kind_label = nullptr;
		QGroupBox *m_channels_group = nullptr;
		QTableWidget *m_channels = nullptr;
		QGroupBox *m_terminals_group = nullptr;
		QTableWidget *m_terminals = nullptr;
		QLabel *m_status = nullptr;
		QPushButton *m_duplicate_button = nullptr;
		QPushButton *m_delete_button = nullptr;
		QPushButton *m_export_button = nullptr;
		QPushButton *m_add_module_button = nullptr;
		QPushButton *m_add_device_button = nullptr;
};

#endif // PLCCATALOGDIALOG_H
