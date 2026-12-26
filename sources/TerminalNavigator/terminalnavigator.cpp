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
#include "terminalnavigator.h"

#include <TerminalNavigator/UndoCommand/placeterminalcommand.h>
#include <TerminalStrip/UndoCommand/jointerminalscommand.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <ElementsCollection/elementslocation.h>
#include <ElementsCollection/xmlelementcollection.h>
#include <diagram.h>
#include <diagramcontent.h>
#include <diagramevent/diagrameventaddelement.h>
#include <elementprovider.h>
#include <qetgraphicsitem/element.h>
#include <qetgraphicsitem/terminalelement.h>
#include <qetproject.h>
#include <undocommand/deleteqgraphicsitemcommand.h>

#include <QApplication>
#include <QCoreApplication>
#include <QDomDocument>
#include <QHash>
#include <QMessageBox>
#include <QMimeData>
#include <QPointer>
#include <QGraphicsView>
#include <QPixmap>
#include <QPushButton>
#include <bordertitleblock.h>

namespace TerminalNavigator
{
	QString mimeType()
	{
		return QStringLiteral("application/x-qet-terminal-uuid");
	}

	QMimeData *mimeDataForUuids(const QVector<QUuid> &uuids)
	{
		QStringList lines_;
		for (const auto &uuid : uuids) {
			lines_ << uuid.toString();
		}
		auto *data_ = new QMimeData();
		data_->setData(mimeType(), lines_.join(QLatin1Char('\n')).toLatin1());
		return data_;
	}

	QVector<QUuid> uuidsFromMimeData(const QMimeData *mime_data)
	{
		QVector<QUuid> uuids_;
		if (!mime_data || !mime_data->hasFormat(mimeType())) {
			return uuids_;
		}
		const auto lines_ = QString::fromLatin1(mime_data->data(mimeType()))
				.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
		for (const auto &line : lines_) {
			const auto uuid_ = QUuid(line.trimmed());
			if (!uuid_.isNull() && !uuids_.contains(uuid_)) {
				uuids_ << uuid_;
			}
		}
		return uuids_;
	}

	QString mimeTypeName()
	{
		return QStringLiteral("application/x-qet-terminal-uuid");
	}

	QSharedPointer<RealTerminal> realTerminalForUuid(QETProject *project,
													 const QUuid &uuid)
	{
		if (!project || uuid.isNull()) {
			return QSharedPointer<RealTerminal>();
		}
		for (TerminalStrip *strip : project->terminalStrip()) {
			if (!strip) {
				continue;
			}
			for (const auto &block : strip->physicalTerminal()) {
				if (!block) {
					continue;
				}
				for (const auto &real : block->realTerminals()) {
					if (real && real->elementUuid() == uuid) {
						return real;
					}
				}
				for (const auto &joined : block->joinedDrawings()) {
					if (joined.drawing && joined.drawing->elementUuid() == uuid) {
						return joined.drawing;
					}
				}
			}
		}
		return QSharedPointer<RealTerminal>();
	}

	Element *freeTerminalElementForUuid(QETProject *project, const QUuid &uuid)
	{
		if (!project || uuid.isNull()) {
			return nullptr;
		}
		for (Diagram *diagram : project->diagrams()) {
			if (!diagram) {
				continue;
			}
			for (Element *element : diagram->elements()) {
				if (!element || element->uuid() != uuid) {
					continue;
				}
				if (qobject_cast<TerminalElement *>(element)) {
					return element;
				}
			}
		}
		return nullptr;
	}

	QVector<Element *> drawingsOf(const QSharedPointer<PhysicalTerminal> &block)
	{
		QVector<Element *> elements_;
		if (!block) {
			return elements_;
		}
		for (const auto &real : block->realTerminals()) {
			if (real && real->element()) {
				elements_ << real->element();
			}
		}
		for (const auto &joined : block->joinedDrawings()) {
			if (joined.drawing && joined.drawing->element()) {
				elements_ << joined.drawing->element();
			}
		}
		return elements_;
	}

	bool hasDrawing(const QSharedPointer<PhysicalTerminal> &block)
	{
		if (!block) {
			return false;
		}
		for (const auto &real : block->realTerminals()) {
			if (real && real->element()) {
				return true;
			}
		}
		for (const auto &joined : block->joinedDrawings()) {
			if (joined.drawing && joined.drawing->element()) {
				return true;
			}
		}
		return false;
	}

	ElementsLocation ensureTerminalSymbol(QETProject *project)
	{
		if (!project) {
			return ElementsLocation();
		}
		auto *collection = project->embeddedElementCollection();
		if (!collection) {
			return ElementsLocation();
		}
		const QString path_ = QStringLiteral("import/terminal.elmt");
		if (!collection->exist(path_)) {
			QDomDocument document_;
			const QString xml_ = QStringLiteral(
				R"(<definition version="0.100.0" type="element" link_type="terminal" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0101}" width="20" height="40" hotspot_x="10" hotspot_y="20">
<names><name lang="en">Terminal</name><name lang="de">Klemme</name></names>
<kindInformations><kindInformation name="type">generic</kindInformation><kindInformation name="function">generic</kindInformation></kindInformations>
<description>
<line x1="0" y1="-10" x2="0" y2="10" style="line-style:normal;line-weight:normal;filling:none;color:black"/>
<terminal x="0" y="-20" orientation="n" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0102}"/>
<terminal x="0" y="20" orientation="s" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0103}"/>
</description></definition>)");
			if (!document_.setContent(xml_)) {
				return ElementsLocation();
			}
			if (!collection->addElementDefinition(QStringLiteral("import"),
												  QStringLiteral("terminal"),
												  document_.documentElement())) {
				return ElementsLocation();
			}
		}
		return ElementsLocation(QStringLiteral("embed://import/terminal.elmt"), project);
	}

	void applyDataToElement(Element *element, const ElementData &data)
	{
		if (!element) {
			return;
		}
		ElementData new_data_ = element->elementData();
		new_data_.m_type = ElementData::Terminal;
		new_data_.setTerminalType(data.terminalType());
		new_data_.setTerminalFunction(data.terminalFunction());
		new_data_.setTerminalForm(data.terminalForm());
		new_data_.setTerminalLED(data.terminalLed());
		new_data_.m_informations = data.m_informations;
		element->setElementData(new_data_);
	}

	bool sheetDiffersFromStrip(Diagram *diagram, TerminalStrip *strip,
							   QString *message)
	{
		if (!diagram || !strip) {
			return false;
		}
		const QString sheet_plant_ = diagram->border_and_titleblock.plant().trimmed();
		const QString sheet_location_ = diagram->border_and_titleblock.locmach().trimmed();
		const auto differs_ = [](const QString &sheet_value, const QString &group_value) {
			return !sheet_value.isEmpty()
					&& sheet_value.compare(group_value.trimmed(), Qt::CaseInsensitive) != 0;
		};
		const bool plant_differs_ = differs_(sheet_plant_, strip->installation());
		const bool location_differs_ = differs_(sheet_location_, strip->location());
		if (!plant_differs_ && !location_differs_) {
			return false;
		}
		if (message)
		{
			const auto text_ = [](const QString &value) {
				return value.trimmed().isEmpty()
						? QCoreApplication::translate("TerminalNavigator", "(none)")
						: value.trimmed();
			};
			*message = QCoreApplication::translate(
						"TerminalNavigator",
						"The sheet belongs to a different installation or location "
						"than the terminal group.\n\n"
						"Sheet:\n  Installation: %1\n  Location: %2\n\n"
						"Terminal group:\n  Installation: %3\n  Location: %4\n\n"
						"Place the terminal anyway?")
					.arg(text_(sheet_plant_), text_(sheet_location_),
						 text_(strip->installation()), text_(strip->location()));
		}
		return true;
	}

	bool startTerminalPlacement(Diagram *diagram, const QUuid &uuid,
								const QPointF &pos)
	{
		if (!diagram || !diagram->project() || diagram->isReadOnly()) {
			return false;
		}
		QETProject *project_ = diagram->project();
		const auto real_ = realTerminalForUuid(project_, uuid);
		if (!real_) {
			return false;
		}
		TerminalStrip *strip_ = real_->parentStrip();
		if (!strip_) {
			return false;
		}

		QString mismatch_;
		if (sheetDiffersFromStrip(diagram, strip_, &mismatch_))
		{
			QWidget *parent_ = QApplication::activeWindow();
			if (!parent_ && !diagram->views().isEmpty()) {
				parent_ = diagram->views().first();
			}
			QMessageBox box_(QMessageBox::Question,
							 QCoreApplication::translate("TerminalNavigator",
														 "Different installation or location"),
							 mismatch_, QMessageBox::NoButton, parent_);
			auto *place_button_ = box_.addButton(
				QCoreApplication::translate("TerminalNavigator", "Place anyway"),
				QMessageBox::AcceptRole);
			auto *cancel_button_ = box_.addButton(QMessageBox::Cancel);
			box_.setDefaultButton(cancel_button_);
			box_.setEscapeButton(cancel_button_);
			box_.exec();
			if (box_.clickedButton() != place_button_) {
				return false;
			}
		}

		ElementsLocation symbol_ = ensureTerminalSymbol(project_);
		if (!symbol_.isElement() || !symbol_.exist()) {
			return false;
		}
		ElementsLocation location_(symbol_);
		auto *event_ = new DiagramEventAddElement(location_, diagram, pos);
		if (!event_->isRunning()) {
			delete event_;
			return false;
		}

		if (real_->isSpare())
		{
			QPointer<TerminalStrip> strip_ptr_ = strip_;
			const auto spare_ = real_;
			event_->placeOnce([spare_, strip_ptr_](Element *placed, QUndoCommand *undo) {
				auto *terminal_ = qobject_cast<TerminalElement *>(placed);
				if (!terminal_ || !strip_ptr_ || !spare_) {
					return;
				}
				applyDataToElement(placed, spare_->spareData());
				if (terminal_->realTerminal()) {
					new PlaceTerminalCommand(strip_ptr_, spare_,
											 terminal_->realTerminal(), undo);
				}
			});
		}
		else
		{
			const auto head_ = real_->isJoinedDrawing() ? real_->blockHead() : real_;
			const auto head_block_ = head_ ? head_->physicalTerminal()
										  : QSharedPointer<PhysicalTerminal>();
			if (!head_ || head_->isSpare() || !head_->element()
				|| !head_block_ || head_block_->terminalStrip() != strip_
				|| head_block_->isJoinedDrawing(head_)) {
				delete event_;
				return false;
			}
			const ElementData source_data_ = real_->terminalData();
			QPointer<TerminalStrip> strip_ptr_ = strip_;
			event_->placeOnce([head_, strip_ptr_, source_data_](Element *placed,
																 QUndoCommand *undo) {
				auto *terminal_ = qobject_cast<TerminalElement *>(placed);
				if (!terminal_ || !strip_ptr_ || !head_ || !terminal_->realTerminal()) {
					return;
				}
				applyDataToElement(placed, source_data_);
				new JoinTerminalsCommand(strip_ptr_, head_,
										 {terminal_->realTerminal()}, undo);
			});
		}

		diagram->setEventInterface(event_);
		return true;
	}

	void showElementOnFolio(Element *element)
	{
		if (!element) {
			return;
		}
		Diagram *diagram_ = element->diagram();
		if (!diagram_) {
			return;
		}
		diagram_->showMe();
		diagram_->clearSelection();
		element->setSelected(true);
		if (auto *view_ = qobject_cast<QGraphicsView *>(diagram_->views().value(0))) {
			QRectF rect_ = element->sceneBoundingRect().adjusted(-160, -160, 160, 160);
			view_->fitInView(rect_, Qt::KeepAspectRatio);
			view_->centerOn(element);
		}
	}

	QList<QUndoCommand *> deleteElementCommands(const QList<Element *> &elements,
												QUndoCommand *parent)
	{
		QList<QUndoCommand *> commands_;
		QHash<Diagram *, QList<Element *>> by_diagram_;
		for (Element *element : elements) {
			if (element && element->diagram()) {
				by_diagram_[element->diagram()] << element;
			}
		}
		for (auto it = by_diagram_.begin() ; it != by_diagram_.end() ; ++it)
		{
			Diagram *diagram_ = it.key();
			const QList<QGraphicsItem *> previous_ = diagram_->selectedItems();
			diagram_->clearSelection();
			for (Element *element : it.value()) {
				element->setSelected(true);
			}
			DiagramContent content_(diagram_, true);
				//The navigator handles the terminal strip side itself:
				//the delete command must not take a terminal out of its strip
			content_.m_terminal_elements.clear();
			diagram_->clearSelection();
			for (QGraphicsItem *item : previous_) {
				if (item->isVisible()) {
					item->setSelected(true);
				}
			}
			commands_ << new DeleteQGraphicsItemCommand(diagram_, content_, parent);
		}
		return commands_;
	}
}
