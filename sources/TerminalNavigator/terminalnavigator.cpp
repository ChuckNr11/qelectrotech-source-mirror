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
#include <TerminalStrip/UndoCommand/addterminaltostripcommand.h>
#include <TerminalStrip/UndoCommand/changeterminalstripdata.h>
#include <TerminalStrip/UndoCommand/jointerminalscommand.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <TerminalStrip/terminalstripdata.h>
#include <ElementsCollection/elementslocation.h>
#include <ElementsCollection/xmlelementcollection.h>
#include <diagram.h>
#include <diagramcontent.h>
#include <diagramevent/diagrameventaddterminals.h>
#include <diagramevent/diagrameventaddelement.h>
#include <elementdialog.h>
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
#include <QSet>
#include <QSettings>
#include <QUndoStack>
#include <algorithm>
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

	namespace
	{
		const QString old_default_element_uuid_ =
				QStringLiteral("{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0101}");

		QDomDocument defaultTerminalElementDocument()
		{
			QDomDocument document_;
			document_.setContent(QStringLiteral(
				R"(<definition version="0.100.0" type="element" link_type="terminal" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0101}" width="30" height="40" hotspot_x="10" hotspot_y="20">
<names><name lang="en">Terminal</name><name lang="de">Klemme</name></names>
<kindInformations><kindInformation name="type">generic</kindInformation><kindInformation name="function">generic</kindInformation></kindInformations>
<description>
<line x1="0" y1="-10" x2="0" y2="-3.5" end1="none" end2="none" length1="1.5" length2="1.5" style="line-style:normal;line-weight:normal;filling:none;color:black"/>
<line x1="0" y1="10" x2="0" y2="3.5" end1="none" end2="none" length1="1.5" length2="1.5" style="line-style:normal;line-weight:normal;filling:none;color:black"/>
<ellipse x="-5" y="-5" width="10" height="10" style="line-style:normal;line-weight:normal;filling:none;color:black" antialias="true"/>
<dynamic_text x="7" y="-4" z="5" text_width="-1" Halignment="AlignLeft" Valignment="AlignTop" frame="false" rotation="0" keep_visual_rotation="false" text_from="ElementInfo" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0104}" font="Liberation Sans,9,-1,5,50,0,0,0,0,0,Regular">
<text></text>
<info_name>label</info_name>
</dynamic_text>
<terminal x="0" y="-10" orientation="n" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0102}"/>
<terminal x="0" y="10" orientation="s" uuid="{a48e4c1e-6f1b-4a4e-9f4d-7e7f1c2a0103}"/>
</description></definition>)"));
			return document_;
		}

		ElementsLocation locationFromStoredPath(QETProject *project,
												const QString &path)
		{
			const QString cleaned_ = path.trimmed();
			if (cleaned_.isEmpty()) {
				return ElementsLocation();
			}
			if (cleaned_.startsWith(QLatin1String("embed://"))) {
				return ElementsLocation(cleaned_, project);
			}
			return ElementsLocation(cleaned_);
		}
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
		const QDomDocument new_definition_ = defaultTerminalElementDocument();
		bool updated_ = false;
		if (!collection->exist(path_)) {
			updated_ = collection->addElementDefinition(
				QStringLiteral("import"), QStringLiteral("terminal"),
				new_definition_.documentElement());
		} else {
				//A symbol written by an earlier version of the navigator only
				//had a line; give it the real terminal shape. A definition
				//the user made itself (another uuid) is left alone.
			const ElementsLocation existing_(
				QStringLiteral("embed://import/terminal.elmt"), project);
			if (existing_.xml().attribute(QStringLiteral("uuid"))
					== old_default_element_uuid_) {
				updated_ = collection->replaceElementDefinition(
					path_, new_definition_.documentElement());
				if (!updated_) {
					updated_ = true;
				}
			} else {
				updated_ = true;
			}
		}
		if (!updated_) {
			return ElementsLocation();
		}
		return ElementsLocation(QStringLiteral("embed://import/terminal.elmt"), project);
	}

	bool isTerminalElementLocation(const ElementsLocation &location)
	{
		return location.isElement() && location.exist()
				&& location.xml().attribute(QStringLiteral("link_type"))
						== QLatin1String("terminal");
	}

	QString globalTerminalElementPath()
	{
		return QSettings().value(QStringLiteral("terminalnavigator/terminal_element"))
				.toString().trimmed();
	}

	void setGlobalTerminalElementPath(const QString &path)
	{
		QSettings settings_;
		const QString cleaned_ = path.trimmed();
		if (cleaned_.isEmpty()) {
			settings_.remove(QStringLiteral("terminalnavigator/terminal_element"));
		} else {
			settings_.setValue(QStringLiteral("terminalnavigator/terminal_element"), cleaned_);
		}
	}

	ElementsLocation terminalSymbolFor(QETProject *project)
	{
		if (!project) {
			return ElementsLocation();
		}
		const QStringList stored_paths_{project->terminalNavigatorElement(),
										globalTerminalElementPath()};
		for (const QString &path_ : stored_paths_) {
			const ElementsLocation location_ = locationFromStoredPath(project, path_);
			if (isTerminalElementLocation(location_)) {
				return location_;
			}
		}
		return ensureTerminalSymbol(project);
	}

	QVector<ElementsLocation> terminalElementsInProject(QETProject *project)
	{
		QVector<ElementsLocation> locations_;
		if (!project) {
			return locations_;
		}
		QSet<QString> seen_;
		const auto add_ = [&locations_, &seen_](const ElementsLocation &location_) {
			if (!isTerminalElementLocation(location_)) {
				return;
			}
			const QString path_ = location_.collectionPath();
			if (path_.isEmpty() || seen_.contains(path_)) {
				return;
			}
			seen_.insert(path_);
			locations_ << location_;
		};
		for (Diagram *diagram_ : project->diagrams()) {
			if (!diagram_) {
				continue;
			}
			for (Element *element_ : diagram_->elements()) {
				if (element_ && (element_->linkType() & Element::Terminale)) {
					add_(element_->location());
				}
			}
		}
		add_(terminalSymbolFor(project));
		std::sort(locations_.begin(), locations_.end(),
				  [](const ElementsLocation &first_, const ElementsLocation &second_) {
			const QString first_name_ = first_.name().isEmpty()
					? first_.baseName() : first_.name();
			const QString second_name_ = second_.name().isEmpty()
					? second_.baseName() : second_.name();
			const int name_order_ = QString::compare(first_name_, second_name_,
													 Qt::CaseInsensitive);
			if (name_order_ != 0) {
				return name_order_ < 0;
			}
			return first_.collectionPath() < second_.collectionPath();
		});
		return locations_;
	}

	bool chooseTerminalElement(QETProject *project, QWidget *parent)
	{
		if (!project || project->isReadOnly()) {
			return false;
		}
		ElementDialog::Fit fit_;
		fit_.link_type = QStringLiteral("terminal");
		const ElementsLocation chosen_ = ElementDialog::getReplacementLocation(fit_, parent);
		if (chosen_.isNull()) {
			return false;
		}
		if (!isTerminalElementLocation(chosen_)) {
			QMessageBox::warning(
				parent, QCoreApplication::translate("TerminalNavigator",
													"Terminal element"),
				QCoreApplication::translate(
					"TerminalNavigator",
					"\"%1\" is not a terminal element. Please choose a symbol whose "
					"link type is terminal.").arg(chosen_.name()));
			return false;
		}
		QMessageBox box_(
			QMessageBox::Question,
			QCoreApplication::translate("TerminalNavigator", "Terminal element"),
			QCoreApplication::translate("TerminalNavigator",
										"Use \"%1\" when placing terminals?")
				.arg(chosen_.name()),
			QMessageBox::NoButton, parent);
		auto *project_button_ = box_.addButton(
			QCoreApplication::translate("TerminalNavigator", "This project"),
			QMessageBox::AcceptRole);
		auto *global_button_ = box_.addButton(
			QCoreApplication::translate("TerminalNavigator",
										"This project and as global default"),
			QMessageBox::AcceptRole);
		auto *cancel_button_ = box_.addButton(QMessageBox::Cancel);
		box_.setDefaultButton(project_button_);
		box_.setEscapeButton(cancel_button_);
		box_.exec();

		const QString path_ = chosen_.collectionPath();
		if (box_.clickedButton() == project_button_) {
			project->setTerminalNavigatorElement(path_);
			return true;
		}
		if (box_.clickedButton() == global_button_) {
			project->setTerminalNavigatorElement(path_);
			setGlobalTerminalElementPath(path_);
			return true;
		}
		return false;
	}

	void renameInstallation(QETProject *project, const QString &old_name,
							const QString &new_name)
	{
		if (!project || project->isReadOnly()) {
			return;
		}
		const QString new_cleaned_ = new_name.trimmed();
		if (old_name.trimmed() == new_cleaned_) {
			return;
		}
		auto *macro_ = new QUndoCommand(
			QCoreApplication::translate("TerminalNavigator", "Rename installation"));
		for (TerminalStrip *strip_ : project->terminalStrip()) {
			if (!strip_ || strip_->installation() != old_name) {
				continue;
			}
			TerminalStripData data_ = strip_->data();
			data_.setInstallation(new_cleaned_);
			new ChangeTerminalStripData(strip_, data_, macro_);
		}
		if (macro_->childCount() > 0) {
			project->undoStack()->push(macro_);
		} else {
			delete macro_;
		}
	}

	void renameLocation(QETProject *project, const QString &installation,
						const QString &old_name, const QString &new_name)
	{
		if (!project || project->isReadOnly()) {
			return;
		}
		const QString new_cleaned_ = new_name.trimmed();
		if (old_name.trimmed() == new_cleaned_) {
			return;
		}
		auto *macro_ = new QUndoCommand(
			QCoreApplication::translate("TerminalNavigator", "Rename location"));
		for (TerminalStrip *strip_ : project->terminalStrip()) {
			if (!strip_ || strip_->installation() != installation
				|| strip_->location() != old_name) {
				continue;
			}
			TerminalStripData data_ = strip_->data();
			data_.setLocation(new_cleaned_);
			new ChangeTerminalStripData(strip_, data_, macro_);
		}
		if (macro_->childCount() > 0) {
			project->undoStack()->push(macro_);
		} else {
			delete macro_;
		}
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

	bool startTerminalPlacement(Diagram *diagram, const QVector<QUuid> &uuids,
								const QPointF &pos)
	{
		if (!diagram || !diagram->project() || diagram->isReadOnly()
			|| uuids.isEmpty()) {
			return false;
		}
		QETProject *project_ = diagram->project();
		QSharedPointer<RealTerminal> first_real_;
		TerminalStrip *strip_ = nullptr;
		for (const QUuid &uuid_ : uuids) {
			const auto real_ = realTerminalForUuid(project_, uuid_);
			if (!real_ || !real_->parentStrip()) {
				continue;
			}
			first_real_ = real_;
			strip_ = real_->parentStrip();
			break;
		}
		if (!first_real_ || !strip_) {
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

		ElementsLocation symbol_ = terminalSymbolFor(project_);
		if (!symbol_.isElement() || !symbol_.exist()) {
			return false;
		}
		auto *event_ = new DiagramEventAddTerminals(diagram, uuids, pos);
		if (!event_->isRunning()) {
			delete event_;
			return false;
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
