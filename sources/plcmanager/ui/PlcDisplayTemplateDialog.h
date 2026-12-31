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
#ifndef PLCDISPLAYTEMPLATEDIALOG_H
#define PLCDISPLAYTEMPLATEDIALOG_H

#include "../PlcDisplayRenderer.h"
#include "../PlcDisplayTemplate.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

/**
	Form-based editor for one declarative PLC display template.
	Parameters, kind and ordered bindings are edited directly and the
	preview is regenerated from the same generated QET definition the
	renderer produces.
*/
class PlcDisplayTemplateDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcDisplayTemplateDialog(
				const PlcDisplayTemplate &display_template,
				const PlcDisplayModule &sample_module,
				const PlcDisplayRack &sample_rack = PlcDisplayRack(),
				QWidget *parent = nullptr);

		PlcDisplayTemplate displayTemplate() const;

	public slots:
		void updatePreview();

	private slots:
		void addBinding();
		void removeBinding();
		void moveBindingUp();
		void moveBindingDown();

	private:
		void loadTemplate(const PlcDisplayTemplate &display_template);
		void fillBindings(const QList<PlcDisplayTemplateBinding> &bindings);
		QList<PlcDisplayTemplateBinding> editedBindings() const;
		void moveSelectedBinding(int delta);
		QDomDocument previewDefinition(const PlcDisplayTemplate &display_template) const;

		PlcDisplayTemplate m_template;
		PlcDisplayModule m_module;
		PlcDisplayRack m_rack;
		bool m_loading = false;

		QLineEdit *m_id = nullptr;
		QLineEdit *m_name = nullptr;
		QLineEdit *m_comment = nullptr;
		QComboBox *m_kind = nullptr;
		QSpinBox *m_width = nullptr;
		QSpinBox *m_row_height = nullptr;
		QSpinBox *m_header_height = nullptr;
		QSpinBox *m_bottom_margin = nullptr;
		QCheckBox *m_show_unused = nullptr;
		QCheckBox *m_show_power = nullptr;
		QCheckBox *m_show_communication = nullptr;
		QTableWidget *m_bindings = nullptr;
		QLabel *m_preview = nullptr;
};

#endif // PLCDISPLAYTEMPLATEDIALOG_H
