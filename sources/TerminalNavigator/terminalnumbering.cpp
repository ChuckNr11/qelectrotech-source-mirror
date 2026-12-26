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
#include "terminalnumbering.h"

#include <TerminalStrip/UndoCommand/addterminaltostripcommand.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <diagram.h>
#include <elementprovider.h>
#include <positionorder.h>
#include <qet.h>
#include <qetgraphicsitem/element.h>
#include <qetgraphicsitem/terminalelement.h>
#include <qetproject.h>
#include <undocommand/changeelementinformationcommand.h>

#include <QCoreApplication>
#include <QSet>
#include <limits>

#include <algorithm>

namespace TerminalNumbering
{
	namespace
	{
		struct Candidate
		{
			QSharedPointer<RealTerminal> terminal;
			Element *element = nullptr;
			bool spare = false;
			bool locked = false;
			QString old_label;
			QString prefix;
			QString suffix;
			QString new_prefix;
			QString new_label;
			bool unsupported_suffix = false;
			int folio = std::numeric_limits<int>::max();
			qreal x = 0;
			qreal y = 0;
			int order = 0;
		};

		QString translate(const char *text)
		{
			return QCoreApplication::translate("TerminalNumbering", text);
		}

		void splitLabel(const QString &label, QString &prefix, QString &suffix)
		{
			const QString trimmed_ = label.trimmed();
			const int colon_ = trimmed_.lastIndexOf(QLatin1Char(':'));
			if (colon_ < 0) {
				prefix = trimmed_;
				suffix.clear();
			} else {
				prefix = trimmed_.left(colon_);
				suffix = trimmed_.mid(colon_ + 1);
			}
		}

		bool isLocked(const ElementData &data)
		{
			return QET::infoFlagIsTrue(
						data.m_informations.value(QStringLiteral("auto_num_locked")).toString());
		}

		QVector<Candidate> buildCandidates(
				const QVector<QSharedPointer<RealTerminal>> &targets,
				const Options &options)
		{
			QVector<Candidate> candidates_;
			QSet<RealTerminal *> seen_;
			int order_ = 0;
			for (const auto &target_ : targets)
			{
				if (!target_) {
					continue;
				}
					//A further drawing is numbered with the level it draws
				const auto real_ = target_->isJoinedDrawing()
						? target_->blockHead() : target_;
				if (!real_ || real_->isJoinedDrawing()
					|| seen_.contains(real_.data())) {
					continue;
				}
				seen_.insert(real_.data());

				Candidate candidate_;
				candidate_.terminal = real_;
				candidate_.spare = real_->isSpare();
				candidate_.element = real_->element();
				if (!candidate_.spare && !candidate_.element) {
					continue;
				}
				const ElementData data_ = real_->terminalData();
				candidate_.locked = isLocked(data_);

				if (candidate_.spare) {
					candidate_.old_label = real_->label();
					candidate_.folio = std::numeric_limits<int>::max();
				} else {
					candidate_.old_label = candidate_.element->actualLabel();
					if (candidate_.old_label.isEmpty()) {
						candidate_.old_label = real_->label();
					}
					const Diagram *diagram_ = candidate_.element->diagram();
					candidate_.folio = diagram_ ? diagram_->folioIndex()
												: std::numeric_limits<int>::max();
					candidate_.x = candidate_.element->pos().x();
					candidate_.y = candidate_.element->pos().y();
				}
				candidate_.order = order_++;

				splitLabel(candidate_.old_label,
						   candidate_.prefix, candidate_.suffix);
				QString wanted_prefix_ = options.prefix.trimmed();
				if (wanted_prefix_.endsWith(QLatin1Char(':'))) {
					wanted_prefix_.chop(1);
				}
				candidate_.new_prefix = wanted_prefix_.isEmpty()
						? candidate_.prefix
						: wanted_prefix_;
				if (!candidate_.suffix.isEmpty())
				{
					bool is_number_ = false;
					candidate_.suffix.toInt(&is_number_);
					if (!is_number_) {
						const bool all_letters_ = std::all_of(
									candidate_.suffix.cbegin(),
									candidate_.suffix.cend(),
									[](QChar c) { return c.isLetter(); });
						candidate_.unsupported_suffix = !(options.also_letters && all_letters_);
					}
				}
				candidates_.append(candidate_);
			}
			return candidates_;
		}

		void sortCandidates(QVector<Candidate> &candidates, Order order)
		{
			std::stable_sort(candidates.begin(), candidates.end(),
							 [order](const Candidate &a, const Candidate &b) {
				if (order == Order::StripOrder) {
					return a.order < b.order;
				}
				const int prefix_cmp_ = a.new_prefix.compare(b.new_prefix, Qt::CaseInsensitive);
				if (prefix_cmp_ != 0) {
					return prefix_cmp_ < 0;
				}
				if (a.folio != b.folio) {
					return a.folio < b.folio;
				}
				const QPointF pa_(a.x, a.y), pb_(b.x, b.y);
				if (order == Order::PlanX) {
					return PositionOrder::roundedXThenY(pa_, pb_);
				}
				return PositionOrder::roundedYThenX(pa_, pb_);
			});
		}

		void numberCandidates(QVector<Candidate> &candidates, const Options &options)
		{
			sortCandidates(candidates, options.order);
			QHash<QString, int> counters_;
			const int step_ = qMax(1, options.step);
			const int start_ = qMax(0, options.start);
			const int digits_ = qMax(0, options.digits);

			for (Candidate &candidate_ : candidates)
			{
				candidate_.new_label = candidate_.old_label;
				if (candidate_.locked) {
					candidate_.unsupported_suffix = false;
					continue;
				}
				const int count_ = counters_.value(candidate_.new_prefix, 0);
				counters_[candidate_.new_prefix] = count_ + 1;
				if (candidate_.unsupported_suffix) {
					continue;
				}
				const int number_ = start_ + count_ * step_;
				QString number_text_ = QString::number(number_);
				if (digits_ > 0) {
					number_text_ = number_text_.rightJustified(digits_, QLatin1Char('0'));
				}
				bool is_number_ = false;
				if (!candidate_.suffix.isEmpty()) {
					candidate_.suffix.toInt(&is_number_);
				}
				if (candidate_.suffix.isEmpty() || is_number_) {
					candidate_.new_label = candidate_.new_prefix
							+ QLatin1Char(':') + number_text_;
				} else if (options.also_letters) {
					candidate_.new_label = candidate_.new_prefix
							+ QLatin1Char(':') + candidate_.suffix + number_text_;
				}
			}
		}

		QVector<Candidate> numberedCandidates(
				const QVector<QSharedPointer<RealTerminal>> &targets,
				const Options &options)
		{
			auto candidates_ = buildCandidates(targets, options);
			numberCandidates(candidates_, options);
			return candidates_;
		}
	}

	QVector<Entry> preview(const QVector<QSharedPointer<RealTerminal>> &targets,
						   const Options &options)
	{
		QVector<Entry> entries_;
		const auto candidates_ = numberedCandidates(targets, options);
		for (const auto &candidate_ : candidates_)
		{
			Entry entry_;
			entry_.terminal = candidate_.terminal;
			entry_.old_label = candidate_.old_label;
			entry_.new_label = candidate_.new_label;
			if (candidate_.locked) {
				entry_.skipped = true;
				entry_.reason = translate("locked");
			} else if (candidate_.unsupported_suffix) {
				entry_.skipped = true;
				entry_.reason = translate("suffix kept");
			}
			entries_ << entry_;
		}
		return entries_;
	}

	QUndoCommand *buildCommand(QETProject *project,
							   const QVector<QSharedPointer<RealTerminal>> &targets,
							   const Options &options,
							   QUndoCommand *parent)
	{
		Q_UNUSED(project)
		auto *macro_ = new QUndoCommand(translate("Number terminals"), parent);
		const auto candidates_ = numberedCandidates(targets, options);

		for (const auto &candidate_ : candidates_)
		{
			if (candidate_.locked || candidate_.unsupported_suffix
				|| candidate_.new_label == candidate_.old_label) {
				continue;
			}
			const auto &real_ = candidate_.terminal;
			if (!real_) {
				continue;
			}
			if (real_->isSpare())
			{
				auto new_data_ = real_->spareData();
				new_data_.m_informations.addValue(QStringLiteral("label"),
												  candidate_.new_label);
				new ChangeSpareTerminalDataCommand(real_, new_data_, macro_);
				continue;
			}
			Element *element_ = real_->element();
			if (!element_) {
				continue;
			}
			const auto old_info_ = element_->elementInformations();
			auto new_info_ = old_info_;
			new_info_.addValue(QStringLiteral("label"), candidate_.new_label);
			if (new_info_ != old_info_) {
				new ChangeElementInformationCommand(element_, old_info_, new_info_, macro_);
			}
				//The further drawings of the level show its new label
			for (const auto &drawing_ : real_->joinedDrawings())
			{
				Element *drawing_element_ = drawing_ ? drawing_->element() : nullptr;
				if (!drawing_element_
					|| drawing_element_->actualLabel() == candidate_.new_label) {
					continue;
				}
				const auto old_drawing_ = drawing_element_->elementInformations();
				auto new_drawing_ = old_drawing_;
				new_drawing_.remove(QStringLiteral("formula"));
				new_drawing_.addValue(QStringLiteral("label"), candidate_.new_label);
				if (new_drawing_ != old_drawing_) {
					new ChangeElementInformationCommand(drawing_element_,
														old_drawing_, new_drawing_, macro_);
				}
			}
		}

		if (macro_->childCount() == 0) {
			delete macro_;
			return nullptr;
		}
		return macro_;
	}

	QVector<QSharedPointer<RealTerminal>> stripTerminals(TerminalStrip *strip)
	{
		return strip ? strip->realTerminals()
					 : QVector<QSharedPointer<RealTerminal>>();
	}

	QVector<QSharedPointer<RealTerminal>> allTerminals(QETProject *project)
	{
		QVector<QSharedPointer<RealTerminal>> terminals_;
		if (!project) {
			return terminals_;
		}
		QSet<RealTerminal *> seen_;
		for (TerminalStrip *strip_ : project->terminalStrip())
		{
			if (!strip_) {
				continue;
			}
			for (const auto &real_ : strip_->realTerminals()) {
				if (real_ && !seen_.contains(real_.data())) {
					seen_.insert(real_.data());
					terminals_ << real_;
				}
			}
		}
			//The free terminals drawn on folios, not in any strip
		project->buildFoliosHolding(ElementData::Terminal, false);
		for (Diagram *diagram_ : project->builtFolios())
		{
			if (!diagram_) {
				continue;
			}
			for (Element *element_ : diagram_->elements())
			{
				auto *terminal_ = qobject_cast<TerminalElement *>(element_);
				if (!terminal_ || terminal_->parentTerminalStrip()) {
					continue;
				}
				const auto real_ = terminal_->realTerminal();
				if (real_ && !seen_.contains(real_.data())) {
					seen_.insert(real_.data());
					terminals_ << real_;
				}
			}
		}
		return terminals_;
	}

	namespace
	{
		bool numericTail(const QString &label, const QString &prefix, int *number)
		{
			if (prefix.isEmpty() || !label.startsWith(prefix)) {
				return false;
			}
			const QString tail_ = label.mid(prefix.size());
			if (tail_.isEmpty()) {
				return false;
			}
			bool ok_ = false;
			const int value_ = tail_.toInt(&ok_);
			if (ok_ && number) {
				*number = value_;
			}
			return ok_;
		}
	}

	TerminalStrip *stripForPlace(QETProject *project,
								 const QString &installation,
								 const QString &location,
								 const QString &group_name)
	{
		if (!project) {
			return nullptr;
		}
		const QString install_ = installation.trimmed();
		const QString location_ = location.trimmed();
		const QString group_ = group_name.trimmed();
		for (TerminalStrip *strip_ : project->terminalStrip()) {
			if (strip_ && strip_->installation().trimmed() == install_
				&& strip_->location().trimmed() == location_
				&& strip_->name().trimmed() == group_) {
				return strip_;
			}
		}
		return nullptr;
	}

	int nextFreeNumber(QETProject *project,
					   const QString &installation,
					   const QString &location,
					   const QString &group_name,
					   const QString &prefix)
	{
		TerminalStrip *strip_ = stripForPlace(project, installation, location, group_name);
		if (!strip_) {
			return 1;
		}
		const QString prefix_ = prefix.trimmed();
		int max_ = -1;
		for (const auto &real_ : strip_->realTerminals()) {
			if (!real_) {
				continue;
			}
			int number_ = 0;
			if (numericTail(real_->label().trimmed(), prefix_, &number_)) {
				max_ = qMax(max_, number_);
			}
		}
		return max_ < 0 ? 1 : max_ + 1;
	}

	QString suggestedFreeLabel(TerminalStrip *strip, const QString &prefix)
	{
		if (!strip) {
			return QString();
		}
		int max_ = -1;
		for (const auto &real_ : strip->realTerminals()) {
			if (!real_) {
				continue;
			}
			int number_ = 0;
			if (numericTail(real_->label().trimmed(), prefix, &number_)) {
				max_ = qMax(max_, number_);
			}
		}
		return prefix + QString::number(max_ < 0 ? 1 : max_ + 1);
	}

	QVector<LabelConflict> duplicateLabels(
			TerminalStrip *strip,
			const QHash<RealTerminal *, QString> &proposed)
	{
		QVector<LabelConflict> conflicts_;
		if (!strip) {
			return conflicts_;
		}
		QHash<QString, int> counts_;
		QHash<QString, QString> shown_;
		for (const auto &real_ : strip->realTerminals())
		{
			if (!real_) {
				continue;
			}
			const QString label_ = (proposed.contains(real_.data())
									? proposed.value(real_.data())
									: real_->label()).trimmed();
			if (label_.isEmpty()) {
				continue;
			}
			const QString key_ = label_.toCaseFolded();
			if (!shown_.contains(key_)) {
				shown_.insert(key_, label_);
			}
			const int count_ = counts_.value(key_, 0) + 1;
			counts_.insert(key_, count_);
			if (count_ == 2) {
				conflicts_.append({strip, shown_.value(key_)});
			}
		}
		return conflicts_;
	}

	QVector<LabelConflict> duplicateLabels(
			QETProject *project,
			const QHash<RealTerminal *, QString> &proposed)
	{
		QVector<LabelConflict> conflicts_;
		if (!project) {
			return conflicts_;
		}
		for (TerminalStrip *strip_ : project->terminalStrip()) {
			conflicts_ += duplicateLabels(strip_, proposed);
		}
		return conflicts_;
	}

	QVector<LabelConflict> duplicateLabelsForElementChanges(
			const QHash<Element *, QString> &proposed_element_labels,
			QString *suggestion)
	{
		QHash<RealTerminal *, QString> proposed_;
		QSet<TerminalStrip *> strips_;
		for (auto it_ = proposed_element_labels.cbegin() ;
			 it_ != proposed_element_labels.cend() ; ++it_) {
			auto *terminal_element_ = qobject_cast<TerminalElement *>(it_.key());
			if (!terminal_element_) {
				continue;
			}
			const auto real_ = terminal_element_->realTerminal();
			if (!real_ || !real_->parentStrip() || real_->isJoinedDrawing()) {
				continue;
			}
			proposed_.insert(real_.data(), it_.value());
			strips_.insert(real_->parentStrip());
		}
		QVector<LabelConflict> conflicts_;
		for (TerminalStrip *strip_ : std::as_const(strips_)) {
			conflicts_ += duplicateLabels(strip_, proposed_);
		}
		if (suggestion && !conflicts_.isEmpty()) {
			const auto &first_ = conflicts_.first();
			if (first_.strip) {
				QString prefix_ = first_.label;
				const int colon_ = prefix_.lastIndexOf(QLatin1Char(':'));
				prefix_ = colon_ >= 0 ? prefix_.left(colon_ + 1) : QString();
				if (!prefix_.isEmpty()) {
					*suggestion = suggestedFreeLabel(first_.strip, prefix_);
				}
			}
		}
		return conflicts_;
	}

	QString duplicateLabelMessage(const QVector<LabelConflict> &conflicts,
								  const QString &suggestion)
	{
		QStringList lines_;
		for (int i_ = 0 ; i_ < conflicts.size() && i_ < 5 ; ++i_) {
			const auto &conflict_ = conflicts.at(i_);
			lines_ << QCoreApplication::translate(
						  "TerminalNumbering", "\"%1\" in terminal group \"%2\"")
						  .arg(conflict_.label,
							   conflict_.strip ? conflict_.strip->name() : QString());
		}
		QString text_ = QCoreApplication::translate(
					"TerminalNumbering",
					"The label is already used in the terminal group:")
				+ QLatin1Char('\n') + lines_.join(QLatin1Char('\n'));
		if (!suggestion.isEmpty()) {
			text_ += QStringLiteral("\n\n")
					+ QCoreApplication::translate("TerminalNumbering",
												  "Next free label: %1").arg(suggestion);
		}
		return text_;
	}
}
