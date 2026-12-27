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
#include "terminalnavigatorsettingswidget.h"

#include <TerminalNavigator/terminalnavigator.h>
#include <ElementsCollection/elementslocation.h>
#include <qetproject.h>

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QVBoxLayout>

TerminalNavigatorSettingsWidget::TerminalNavigatorSettingsWidget(QWidget *parent) :
	QWidget(parent)
{
	m_terminal_element_cb = new QComboBox(this);
	m_terminal_element_cb->setObjectName(QStringLiteral("terminal_element_combo"));
	m_terminal_element_cb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_terminal_element_cb->setToolTip(
		tr("Terminal element used when placing terminals"));

	m_choose_button = new QPushButton(tr("..."), this);
	m_choose_button->setObjectName(QStringLiteral("terminal_element_button"));
	m_choose_button->setToolTip(
		tr("Choose the terminal element used when placing terminals"));
	m_choose_button->setAccessibleName(
		tr("Choose the terminal element used when placing terminals"));

	auto *row_ = new QHBoxLayout();
	row_->setContentsMargins(0, 0, 0, 0);
	row_->addWidget(m_terminal_element_cb, 1);
	row_->addWidget(m_choose_button);

	auto *form_ = new QFormLayout();
	form_->addRow(tr("Terminal element :"), row_);

	auto *layout_ = new QVBoxLayout(this);
	layout_->setContentsMargins(0, 0, 0, 0);
	layout_->addLayout(form_);
	layout_->addStretch(1);

	connect(m_terminal_element_cb,
			QOverload<int>::of(&QComboBox::activated),
			this, &TerminalNavigatorSettingsWidget::terminalElementActivated);
	connect(m_choose_button, &QPushButton::clicked,
			this, &TerminalNavigatorSettingsWidget::chooseTerminalElement);

	reloadTerminalElements();
}

void TerminalNavigatorSettingsWidget::setProject(QETProject *project)
{
	if (m_project == project) {
		reloadTerminalElements();
		return;
	}
	m_project = project;
	reloadTerminalElements();
}

void TerminalNavigatorSettingsWidget::reloadTerminalElements()
{
	const QSignalBlocker blocker_(m_terminal_element_cb);
	m_terminal_element_cb->clear();
	const bool editable_ = m_project && !m_project->isReadOnly();
	m_terminal_element_cb->setEnabled(editable_);
	m_choose_button->setEnabled(editable_);
	if (!m_project) {
		return;
	}
	const auto symbols_ = TerminalNavigator::terminalElementsInProject(m_project);
	for (const ElementsLocation &location_ : symbols_) {
		QString name_ = location_.name();
		if (name_.isEmpty()) {
			name_ = location_.baseName();
		}
		const QString path_ = location_.collectionPath();
		m_terminal_element_cb->addItem(location_.icon(), name_, path_);
		m_terminal_element_cb->setItemData(
			m_terminal_element_cb->count() - 1, path_, Qt::ToolTipRole);
	}
	const ElementsLocation current_ = TerminalNavigator::terminalSymbolFor(m_project);
	const int index_ = m_terminal_element_cb->findData(current_.collectionPath());
	if (index_ >= 0) {
		m_terminal_element_cb->setCurrentIndex(index_);
	} else if (m_terminal_element_cb->count() > 0) {
		m_terminal_element_cb->setCurrentIndex(0);
	}
}

void TerminalNavigatorSettingsWidget::terminalElementActivated(int index)
{
	if (!m_project || m_project->isReadOnly() || index < 0) {
		return;
	}
	const QString path_ = m_terminal_element_cb->itemData(index).toString();
	if (!path_.isEmpty() && path_ != m_project->terminalNavigatorElement()) {
		m_project->setTerminalNavigatorElement(path_);
	}
}

void TerminalNavigatorSettingsWidget::chooseTerminalElement()
{
	if (TerminalNavigator::chooseTerminalElement(m_project, this)) {
		reloadTerminalElements();
	}
}
