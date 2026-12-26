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
#ifndef TERMINALNAVIGATORPROPERTIESWIDGET_H
#define TERMINALNAVIGATORPROPERTIESWIDGET_H

#include <QWidget>
#include <properties/elementdata.h>

class QCheckBox;
class QComboBox;
class QLineEdit;

/**
	@brief The TerminalNavigatorPropertiesWidget class
	The properties of a terminal as the terminal manager shows them:
	label, type, function, form, LED, colour, section, width, catalog
	product, manufacturer, reference, separator plate and end stop.
	It only edits an ElementData; writing it back is the caller's job.
*/
class TerminalNavigatorPropertiesWidget : public QWidget
{
	Q_OBJECT

	public:
		explicit TerminalNavigatorPropertiesWidget(QWidget *parent = nullptr);

		void setData(const ElementData &data);
		void setLabelEditable(bool editable);
		ElementData apply(const ElementData &base, bool apply_label) const;

	signals:
		void changed();

	private slots:
		void catalogEntryActivated(int index);

	private:
		QLineEdit *m_label_edit = nullptr;
		QComboBox *m_type_cb = nullptr;
		QComboBox *m_function_cb = nullptr;
		QComboBox *m_form_cb = nullptr;
		QCheckBox *m_led_cb = nullptr;
		QComboBox *m_color_cb = nullptr;
		QComboBox *m_section_cb = nullptr;
		QComboBox *m_width_cb = nullptr;
		QComboBox *m_catalog_cb = nullptr;
		QComboBox *m_manufacturer_cb = nullptr;
		QLineEdit *m_reference_edit = nullptr;
		QCheckBox *m_separator_cb = nullptr;
		QCheckBox *m_endstop_cb = nullptr;
		bool m_loading = false;
};

#endif // TERMINALNAVIGATORPROPERTIESWIDGET_H
