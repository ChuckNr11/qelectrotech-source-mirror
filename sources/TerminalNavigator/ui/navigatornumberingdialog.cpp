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
#include "navigatornumberingdialog.h"

#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <qetproject.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSet>
#include <QSpinBox>
#include <QTreeWidget>
#include <QUndoStack>
#include <QVBoxLayout>

namespace
{
	constexpr int SelectedScope = 0;
	constexpr int StripScope = 1;
	constexpr int ProjectScope = 2;
}

NavigatorNumberingDialog::NavigatorNumberingDialog(
		QETProject *project,
		const QVector<QSharedPointer<RealTerminal>> &selected,
		TerminalStrip *strip,
		QWidget *parent) :
	QDialog(parent),
	m_project(project),
	m_selected(selected),
	m_strip(strip)
{
	setWindowTitle(tr("Terminal numbering"));
	setMinimumSize(620, 480);

	m_scope_cb = new QComboBox(this);
	if (!m_selected.isEmpty()) {
		m_scope_cb->addItem(tr("Selected terminals"), SelectedScope);
	}

	TerminalStrip *context_strip_ = strip;
	if (!context_strip_) {
		for (const auto &real_ : selected) {
			if (real_ && real_->parentStrip()) {
				context_strip_ = real_->parentStrip();
				break;
			}
		}
	}
	if (!context_strip_) {
		m_strip = nullptr;
	}
	if (context_strip_) {
		m_scope_cb->addItem(tr("Current terminal group"), StripScope);
	}
	m_scope_cb->addItem(tr("All terminals of the project"), ProjectScope);
	if (m_selected.isEmpty() && !context_strip_) {
		m_scope_cb->setCurrentIndex(m_scope_cb->findData(ProjectScope));
	}

	m_order_cb = new QComboBox(this);
	m_order_cb->addItem(tr("Plan order (X then Y)"),
						static_cast<int>(TerminalNumbering::Order::PlanX));
	m_order_cb->addItem(tr("Plan order (Y then X)"),
						static_cast<int>(TerminalNumbering::Order::PlanY));
	m_order_cb->addItem(tr("Group order"),
						static_cast<int>(TerminalNumbering::Order::StripOrder));

	m_prefix_edit = new QLineEdit(this);
	m_prefix_edit->setToolTip(
		tr("Label prefix, for example \"X1\" or \"X1:\". "
		   "Leave empty to keep the prefix each terminal has."));

	m_start_sb = new QSpinBox(this);
	m_start_sb->setRange(0, 999999);
	m_start_sb->setValue(1);
	m_step_sb = new QSpinBox(this);
	m_step_sb->setRange(1, 9999);
	m_step_sb->setValue(1);
	m_digits_sb = new QSpinBox(this);
	m_digits_sb->setRange(0, 8);
	m_digits_sb->setValue(0);
	m_digits_sb->setSpecialValueText(tr("none"));
	m_letters_cb = new QCheckBox(tr("Also number letter suffixes (N, PE...)"), this);

		//Last values used, remembered in the application settings
	QSettings settings_;
	m_prefix_edit->setText(settings_.value(QStringLiteral("terminalnavigator/numbering/prefix")).toString());
	m_start_sb->setValue(settings_.value(QStringLiteral("terminalnavigator/numbering/start"), 1).toInt());
	m_step_sb->setValue(settings_.value(QStringLiteral("terminalnavigator/numbering/step"), 1).toInt());
	m_digits_sb->setValue(settings_.value(QStringLiteral("terminalnavigator/numbering/digits"), 0).toInt());
	m_letters_cb->setChecked(settings_.value(QStringLiteral("terminalnavigator/numbering/letters"), false).toBool());
	const int order_index_ = m_order_cb->findData(
		settings_.value(QStringLiteral("terminalnavigator/numbering/order"),
						static_cast<int>(TerminalNumbering::Order::PlanX)).toInt());
	if (order_index_ >= 0) {
		m_order_cb->setCurrentIndex(order_index_);
	}

	m_preview_tree = new QTreeWidget(this);
	m_preview_tree->setColumnCount(3);
	m_preview_tree->setHeaderLabels({tr("Current"), tr("New"), tr("Note")});
	m_preview_tree->setRootIsDecorated(false);
	m_preview_tree->header()->setStretchLastSection(true);
	m_preview_tree->setSelectionMode(QAbstractItemView::NoSelection);

	auto *buttons_ = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
										  this);
	m_ok_button = buttons_->button(QDialogButtonBox::Ok);
	connect(buttons_, &QDialogButtonBox::accepted, this, &NavigatorNumberingDialog::accept);
	connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *form_ = new QFormLayout();
	form_->addRow(tr("Scope :"), m_scope_cb);
	form_->addRow(tr("Order :"), m_order_cb);
	form_->addRow(tr("Prefix :"), m_prefix_edit);
	form_->addRow(tr("First number :"), m_start_sb);
	form_->addRow(tr("Step :"), m_step_sb);
	form_->addRow(tr("Digits :"), m_digits_sb);
	form_->addRow(QString(), m_letters_cb);

	auto *layout_ = new QVBoxLayout(this);
	layout_->addLayout(form_);
	layout_->addWidget(m_preview_tree);
	layout_->addWidget(buttons_);

	connect(m_scope_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &NavigatorNumberingDialog::updatePreview);
	connect(m_order_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &NavigatorNumberingDialog::updatePreview);
	connect(m_prefix_edit, &QLineEdit::textChanged,
			this, &NavigatorNumberingDialog::updatePreview);
	connect(m_start_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NavigatorNumberingDialog::updatePreview);
	connect(m_step_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NavigatorNumberingDialog::updatePreview);
	connect(m_digits_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NavigatorNumberingDialog::updatePreview);
	connect(m_letters_cb, &QCheckBox::toggled,
			this, &NavigatorNumberingDialog::updatePreview);

	updatePreview();
}

QVector<QSharedPointer<RealTerminal>> NavigatorNumberingDialog::scopeTargets() const
{
	if (!m_project) {
		return {};
	}
	const int scope_ = m_scope_cb->currentData().toInt();
	if (scope_ == SelectedScope) {
		return m_selected;
	}
	if (scope_ == StripScope) {
		return TerminalNumbering::stripTerminals(m_strip);
	}
	return TerminalNumbering::allTerminals(m_project);
}

TerminalNumbering::Options NavigatorNumberingDialog::options() const
{
	TerminalNumbering::Options options_;
	options_.prefix = m_prefix_edit->text().trimmed();
	options_.start = m_start_sb->value();
	options_.step = m_step_sb->value();
	options_.digits = m_digits_sb->value();
	options_.also_letters = m_letters_cb->isChecked();
	options_.order = static_cast<TerminalNumbering::Order>(
				m_order_cb->currentData().toInt());
	return options_;
}

QVector<TerminalNumbering::Entry> NavigatorNumberingDialog::preview() const
{
	return TerminalNumbering::preview(scopeTargets(), options());
}

QVector<TerminalNumbering::LabelConflict> NavigatorNumberingDialog::labelConflicts() const
{
	QHash<RealTerminal *, QString> proposed_;
	for (const auto &entry_ : preview()) {
		if (!entry_.skipped && entry_.terminal) {
			proposed_.insert(entry_.terminal.data(), entry_.new_label);
		}
	}
	return TerminalNumbering::duplicateLabels(m_project, proposed_);
}

void NavigatorNumberingDialog::updatePreview()
{
	const auto entries_ = preview();
	const auto conflicts_ = labelConflicts();
	QSet<QString> conflict_keys_;
	for (const auto &conflict_ : conflicts_) {
		conflict_keys_.insert(
			QString::number(reinterpret_cast<quintptr>(conflict_.strip))
			+ QLatin1Char('|') + conflict_.label.toCaseFolded());
	}
	m_preview_tree->clear();
	int changes_ = 0;
	for (const auto &entry_ : entries_)
	{
		auto *item_ = new QTreeWidgetItem(m_preview_tree);
		item_->setText(0, entry_.old_label.isEmpty() ? tr("(no label)") : entry_.old_label);
		item_->setText(1, entry_.new_label.isEmpty() ? tr("(no label)") : entry_.new_label);
		TerminalStrip *strip_ = entry_.terminal ? entry_.terminal->parentStrip() : nullptr;
		const QString conflict_key_ = strip_
				? QString::number(reinterpret_cast<quintptr>(strip_))
				  + QLatin1Char('|') + entry_.new_label.toCaseFolded()
				: QString();
		if (entry_.skipped) {
			item_->setText(2, entry_.reason);
		} else if (conflict_keys_.contains(conflict_key_)) {
			item_->setText(2, tr("duplicate"));
		} else if (entry_.new_label == entry_.old_label) {
			item_->setText(2, tr("unchanged"));
		} else {
			item_->setText(2, tr("numbered"));
			++changes_;
		}
	}
	if (m_ok_button) {
		m_ok_button->setEnabled(changes_ > 0 && conflicts_.isEmpty());
	}
}

void NavigatorNumberingDialog::accept()
{
	if (!m_project) {
		QDialog::reject();
		return;
	}
	const auto conflicts_ = labelConflicts();
	if (!conflicts_.isEmpty()) {
		QStringList lines_;
		for (int i_ = 0 ; i_ < conflicts_.size() && i_ < 5 ; ++i_) {
			const auto &conflict_ = conflicts_.at(i_);
			lines_ << tr("\"%1\" in terminal group \"%2\"")
						  .arg(conflict_.label,
							   conflict_.strip ? conflict_.strip->name() : QString());
		}
		QString suggestion_;
		const auto &first_ = conflicts_.first();
		if (first_.strip) {
			QString prefix_ = m_prefix_edit->text().trimmed();
			if (prefix_.isEmpty()) {
				const int colon_ = first_.label.lastIndexOf(QLatin1Char(':'));
				if (colon_ >= 0) {
					prefix_ = first_.label.left(colon_ + 1);
				}
			}
			const QString free_ = TerminalNumbering::suggestedFreeLabel(first_.strip, prefix_);
			if (!free_.isEmpty()) {
				suggestion_ = QStringLiteral(" ") + tr("Next free label: %1").arg(free_);
			}
		}
		QMessageBox::warning(
			this, tr("Duplicate terminal label"),
			tr("Numbering would create duplicate labels:") + QStringLiteral("\\n")
				+ lines_.join(QLatin1Char('\\n')) + suggestion_);
		return;
	}
	QSettings settings_;
	settings_.setValue(QStringLiteral("terminalnavigator/numbering/prefix"), m_prefix_edit->text());
	settings_.setValue(QStringLiteral("terminalnavigator/numbering/start"), m_start_sb->value());
	settings_.setValue(QStringLiteral("terminalnavigator/numbering/step"), m_step_sb->value());
	settings_.setValue(QStringLiteral("terminalnavigator/numbering/digits"), m_digits_sb->value());
	settings_.setValue(QStringLiteral("terminalnavigator/numbering/letters"), m_letters_cb->isChecked());
	settings_.setValue(QStringLiteral("terminalnavigator/numbering/order"), m_order_cb->currentData().toInt());

	auto *command_ = TerminalNumbering::buildCommand(m_project, scopeTargets(), options());
	if (command_) {
		m_project->undoStack()->push(command_);
	}
	QDialog::accept();
}
