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
#include "PlcDisplayTemplateLibraryDialog.h"
#include "PlcDisplayTemplateDialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTreeWidget>
#include <QVBoxLayout>

PlcDisplayTemplateLibraryDialog::PlcDisplayTemplateLibraryDialog(
		PlcDisplayTemplateLibrary *library,
		const PlcDisplayModule &sample_module,
		const PlcDisplayRack &sample_rack,
		QWidget *parent) :
	QDialog(parent),
	m_library(library),
	m_module(sample_module),
	m_rack(sample_rack)
{
	setObjectName(QStringLiteral("plc_display_template_library_dialog"));
	setModal(true);
	setWindowTitle(tr("PLC Display Templates"));
	setMinimumSize(760, 420);
	auto *layout = new QVBoxLayout(this);

	m_list = new QTreeWidget(this);
	m_list->setObjectName(QStringLiteral("plc_display_templates"));
	m_list->setColumnCount(4);
	m_list->setHeaderLabels({tr("Name"), tr("Kind"), tr("ID"), tr("Source")});
	m_list->setRootIsDecorated(false);
	m_list->setAlternatingRowColors(true);
	m_list->header()->setStretchLastSection(false);
	m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
	m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
	m_list->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
	m_list->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
	layout->addWidget(m_list, 1);

	auto *buttons_layout = new QHBoxLayout();
	m_duplicate_button = new QPushButton(tr("Duplicate"), this);
	m_duplicate_button->setObjectName(QStringLiteral("plc_display_library_duplicate"));
	m_edit_button = new QPushButton(tr("Edit..."), this);
	m_edit_button->setObjectName(QStringLiteral("plc_display_library_edit"));
	m_delete_button = new QPushButton(tr("Delete"), this);
	m_delete_button->setObjectName(QStringLiteral("plc_display_library_delete"));
	m_import_button = new QPushButton(tr("Import..."), this);
	m_import_button->setObjectName(QStringLiteral("plc_display_library_import"));
	m_export_button = new QPushButton(tr("Export..."), this);
	m_export_button->setObjectName(QStringLiteral("plc_display_library_export"));
	buttons_layout->addWidget(m_duplicate_button);
	buttons_layout->addWidget(m_edit_button);
	buttons_layout->addWidget(m_delete_button);
	buttons_layout->addStretch(1);
	buttons_layout->addWidget(m_import_button);
	buttons_layout->addWidget(m_export_button);
	layout->addLayout(buttons_layout);

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_display_library_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);

	auto *close_buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	connect(close_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(close_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(m_list, &QTreeWidget::currentItemChanged,
			this, [this](QTreeWidgetItem *, QTreeWidgetItem *) { updateButtons(); });
	connect(m_list, &QTreeWidget::itemDoubleClicked,
			this, [this](QTreeWidgetItem *, int) { editSelected(); });
	connect(m_duplicate_button, &QPushButton::clicked,
			this, &PlcDisplayTemplateLibraryDialog::duplicateSelected);
	connect(m_edit_button, &QPushButton::clicked,
			this, &PlcDisplayTemplateLibraryDialog::editSelected);
	connect(m_delete_button, &QPushButton::clicked,
			this, &PlcDisplayTemplateLibraryDialog::deleteSelected);
	connect(m_import_button, &QPushButton::clicked,
			this, &PlcDisplayTemplateLibraryDialog::importTemplate);
	connect(m_export_button, &QPushButton::clicked,
			this, &PlcDisplayTemplateLibraryDialog::exportTemplate);
	layout->addWidget(close_buttons);

	if (m_library) {
		QStringList errors;
		m_library->reload(&errors);
		if (!errors.isEmpty())
			showError(errors.join(QLatin1Char('\n')));
	}
	refreshList();
}

QUuid PlcDisplayTemplateLibraryDialog::selectedTemplateUuid() const
{
	const QTreeWidgetItem *item = m_list ? m_list->currentItem() : nullptr;
	return item ? QUuid(item->data(0, Qt::UserRole).toString()) : QUuid();
}

bool PlcDisplayTemplateLibraryDialog::isBuiltIn(const QUuid &uuid) const
{
	for (const PlcDisplayTemplate &item : PlcDisplayTemplate::builtInTemplates())
		if (item.uuid == uuid)
			return true;
	return false;
}

QString PlcDisplayTemplateLibraryDialog::uniqueId(const QString &base) const
{
	QSet<QString> used;
	if (m_library) {
		for (const PlcDisplayTemplate &item : m_library->allTemplates())
			used.insert(item.id);
	}
	QString candidate = base;
	int number = 2;
	while (used.contains(candidate))
		candidate = base + QStringLiteral("_%1").arg(number++);
	return candidate;
}

void PlcDisplayTemplateLibraryDialog::refreshList(const QUuid &select_uuid)
{
	const QUuid wanted = select_uuid.isNull() ? selectedTemplateUuid() : select_uuid;
	m_list->clear();
	if (m_library) {
		for (const PlcDisplayTemplate &item : m_library->allTemplates()) {
			auto *row = new QTreeWidgetItem(m_list);
			row->setText(0, item.name);
			row->setText(1, item.kind);
			row->setText(2, item.id);
			row->setText(3, isBuiltIn(item.uuid) ? tr("built-in") : tr("user"));
			row->setData(0, Qt::UserRole, item.uuid.toString());
			if (item.uuid == wanted)
				m_list->setCurrentItem(row);
		}
	}
	updateButtons();
}

void PlcDisplayTemplateLibraryDialog::updateButtons()
{
	const QUuid uuid = selectedTemplateUuid();
	const bool has_selection = !uuid.isNull();
	if (m_duplicate_button) m_duplicate_button->setEnabled(has_selection);
	if (m_edit_button) m_edit_button->setEnabled(has_selection);
	if (m_delete_button) m_delete_button->setEnabled(has_selection && !isBuiltIn(uuid));
	if (m_export_button) m_export_button->setEnabled(has_selection);
}

void PlcDisplayTemplateLibraryDialog::showError(const QString &error)
{
	if (m_status) m_status->setText(error);
}

void PlcDisplayTemplateLibraryDialog::duplicateSelected()
{
	if (!m_library) return;
	const PlcDisplayTemplate source = m_library->find(selectedTemplateUuid());
	if (source.isNull()) return;
	PlcDisplayTemplate copy = source.copied();
	if (isBuiltIn(source.uuid) || source.id.startsWith(QStringLiteral("builtin_"))) {
		copy.id = source.kind + QStringLiteral("_custom");
		copy.name = source.name + tr(" (custom)");
	} else if (source.id.endsWith(QStringLiteral("_copy"))) {
		copy.id = source.id;
		copy.name = source.name + tr(" (copy)");
	}
	copy.id = uniqueId(copy.id);
	QString error;
	if (!m_library->saveTemplate(copy, &error)) {
		showError(error);
		return;
	}
	showError(QString());
	refreshList(copy.uuid);
}

void PlcDisplayTemplateLibraryDialog::editSelected()
{
	if (!m_library) return;
	const PlcDisplayTemplate source = m_library->find(selectedTemplateUuid());
	if (source.isNull()) return;
	const bool builtin = isBuiltIn(source.uuid);
	PlcDisplayTemplateDialog dialog(source, m_module, m_rack, this);
	if (dialog.exec() != QDialog::Accepted) return;
	PlcDisplayTemplate updated = dialog.displayTemplate();
	if (builtin) {
		const PlcDisplayTemplate original =
				PlcDisplayTemplate::builtInTemplate(updated.kind);
		updated.uuid = QUuid::createUuid();
		if (updated.id.startsWith(QStringLiteral("builtin_")))
			updated.id = updated.kind + QStringLiteral("_custom");
		if (!original.isNull() && updated.name == original.name)
			updated.name += tr(" (custom)");
		updated.id = uniqueId(updated.id);
	}
	QString error;
	if (!m_library->saveTemplate(updated, &error)) {
		showError(error);
		return;
	}
	showError(QString());
	refreshList(updated.uuid);
}

void PlcDisplayTemplateLibraryDialog::deleteSelected()
{
	if (!m_library) return;
	const QUuid uuid = selectedTemplateUuid();
	if (uuid.isNull() || isBuiltIn(uuid)) return;
	const PlcDisplayTemplate item = m_library->find(uuid);
	const QString question = tr("Delete the user template \"%1\"?").arg(item.name);
	if (QMessageBox::question(this, tr("PLC Display Templates"), question)
			!= QMessageBox::Yes)
		return;
	QString error;
	if (!m_library->removeTemplate(uuid, &error)) {
		showError(error);
		return;
	}
	showError(QString());
	refreshList();
}

void PlcDisplayTemplateLibraryDialog::importTemplate()
{
	if (!m_library) return;
	const QString path = QFileDialog::getOpenFileName(
				this, tr("Import PLC display template"), QString(),
				tr("PLC display templates (*.qetplcdisp)"));
	if (path.isEmpty()) return;
	QString error;
	if (!m_library->importTemplate(path, &error)) {
		showError(error);
		return;
	}
	showError(QString());
	refreshList();
}

void PlcDisplayTemplateLibraryDialog::exportTemplate()
{
	if (!m_library) return;
	const QUuid uuid = selectedTemplateUuid();
	if (uuid.isNull()) return;
	const PlcDisplayTemplate item = m_library->find(uuid);
	QString suggested = item.id.isEmpty() ? item.name : item.id;
	if (!suggested.endsWith(QStringLiteral(".qetplcdisp")))
		suggested += QStringLiteral(".qetplcdisp");
	const QString path = QFileDialog::getSaveFileName(
				this, tr("Export PLC display template"), suggested,
				tr("PLC display templates (*.qetplcdisp)"));
	if (path.isEmpty()) return;
	QString error;
	if (!m_library->exportTemplate(uuid, path, &error)) {
		showError(error);
		return;
	}
	showError(tr("Exported to %1").arg(QFileInfo(path).absoluteFilePath()));
}
