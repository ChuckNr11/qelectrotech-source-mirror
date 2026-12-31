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
#ifndef PLCREPORTQUERYWIDGET_H
#define PLCREPORTQUERYWIDGET_H

#include <factory/ui/tablevariables.h>

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

/**
	Column chooser for one of the PLC Navigator's standard lists. It
	builds the query of the selected report from the chosen columns and
	stores/loads named column sets through PlcReports.
*/
class PlcReportQueryWidget : public QWidget, public TitleVariablesSource
{
	Q_OBJECT

	public:
		explicit PlcReportQueryWidget(const QString &report_id = QStringLiteral("io"),
									  QWidget *parent = nullptr);
		~PlcReportQueryWidget() override;

		QVector<TableVariables::Variable> titleVariables() const override;
		QString modelIdentifier() const;
		QString reportId() const {return m_report_id;}
		void setReport(const QString &report_id);
		void setReportSelectorVisible(bool visible);
		QString queryStr() const;
		QString queryStr(const QStringList &columns) const;
		QStringList selectedKeys() const;
		QStringList availableKeys() const;
		bool setFields(const QStringList &fields);
		void setQuery(const QString &query);

	signals:
		void reportChanged(const QString &report_id);

	private slots:
		void onReportIndexChanged(int index);
		void onAvailableItemDoubleClicked(QListWidgetItem *item);
		void onChosenItemDoubleClicked(QListWidgetItem *item);
		void addField();
		void removeField();
		void moveFieldUp();
		void moveFieldDown();
		void saveProfile();
		void loadProfile();
		void deleteProfile();

	private:
		void populateReport();
		void refreshProfiles();
		void resetLists();
		void updateQueryLine();

		QComboBox *m_report_combo = nullptr;
		QLabel *m_report_label = nullptr;
		QComboBox *m_profile_combo = nullptr;
		QListWidget *m_available_list = nullptr;
		QListWidget *m_choosen_list = nullptr;
		QLineEdit *m_query_line = nullptr;
		QList<QListWidgetItem *> m_items_list;
		QString m_report_id = QStringLiteral("io");
};

#endif // PLCREPORTQUERYWIDGET_H
