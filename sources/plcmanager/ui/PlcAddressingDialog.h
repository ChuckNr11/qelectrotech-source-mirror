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
#ifndef PLCADDRESSINGDIALOG_H
#define PLCADDRESSINGDIALOG_H

#include "../PlcAddressing.h"

#include <QDialog>
#include <QList>
#include <QStringList>
#include <QUuid>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QETProject;

/**
	Preview and apply automatic address assignment and tag generation for
	selected channels, in one undo step.
*/
class PlcAddressingDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcAddressingDialog(QETProject *project,
									 const QList<QUuid> &channel_uuids,
									 QWidget *parent = nullptr);

		bool onlyEmpty() const;
		PlcAddressAllocationMode mode() const;
		QString schemeId() const;
		void refreshPreview();
		QString errorText() const;

	private slots:
		void apply();

	private:
		QString channelLabel(const QUuid &channel_uuid) const;

		QETProject *m_project = nullptr;
		QList<QUuid> m_channel_uuids;
		QCheckBox *m_only_empty = nullptr;
		QComboBox *m_mode = nullptr;
		QComboBox *m_scheme = nullptr;
		QTableWidget *m_table = nullptr;
		QLabel *m_status = nullptr;
		QPushButton *m_apply_button = nullptr;
};

#endif // PLCADDRESSINGDIALOG_H
