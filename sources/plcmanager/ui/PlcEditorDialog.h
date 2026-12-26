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
#ifndef PLCEDITORDIALOG_H
#define PLCEDITORDIALOG_H

#include "../PlcModel.h"

#include <QDialog>
#include <QHash>

class QComboBox;
class QLineEdit;
class QTableWidget;

/**
	Properties dialog for a station, device, module or channel. It edits
	the shown fields of a copied model object and validates required and
	numeric fields; unknown XML fields and UUIDs of the passed object stay
	on the result.
*/
class PlcEditorDialog : public QDialog
{
	Q_OBJECT

	public:
		enum class Kind {
			Station,
			Device,
			Module,
			Channel
		};

		explicit PlcEditorDialog(Kind kind, QWidget *parent = nullptr);

		void setStation(const PlcStation &station);
		void setDevice(const PlcDevice &device);
		void setModule(const PlcModule &module);
		void setChannel(const PlcChannel &channel);
		void setChannelTerminals(const QList<PlcTerminal> &terminals);

		PlcStation station() const;
		PlcDevice device() const;
		PlcModule module() const;
		PlcChannel channel() const;

		bool validate(QString *error = nullptr) const;
		void accept() override;

	private:
		void addLine(const QString &key, const QString &label);
		QString text(const QString &key) const;
		void setText(const QString &key, const QString &value);
		void addChannelFields();
		void addTerminalEditor();
		void addTerminalRow(const PlcTerminal &terminal);
		void removeSelectedTerminal();
		QList<PlcTerminal> editedTerminals(
				const QList<PlcTerminal> &originals) const;

		Kind m_kind;
		QHash<QString, QLineEdit *> m_edits;
		QHash<QString, QComboBox *> m_combos;
		PlcStation m_station;
		PlcDevice m_device;
		PlcModule m_module;
		PlcChannel m_channel;
		QTableWidget *m_terminals = nullptr;
};

#endif // PLCEDITORDIALOG_H
