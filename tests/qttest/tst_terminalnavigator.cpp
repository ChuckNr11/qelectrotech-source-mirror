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
#include "qetapptest.h"

#include <TerminalNavigator/terminalicons.h>
#include <TerminalNavigator/terminalnavigator.h>
#include <TerminalNavigator/terminalnumbering.h>
#include <TerminalNavigator/UndoCommand/createterminalcommand.h>
#include <TerminalNavigator/UndoCommand/detachterminalcommand.h>
#include <TerminalNavigator/UndoCommand/placeterminalcommand.h>
#include <TerminalNavigator/UndoCommand/removeterminalcommand.h>
#include <TerminalNavigator/ui/terminalnavigatordockwidget.h>
#include <TerminalNavigator/ui/terminalnavigatorsettingsdialog.h>
#include <TerminalNavigator/ui/terminalnavigatorsettingswidget.h>
#include <TerminalNavigator/ui/terminalnavigatorpropertieswidget.h>
#include <TerminalNavigator/ui/newterminaldialog.h>
#include <TerminalNavigator/ui/terminalstripeditdialog.h>
#include <TerminalStrip/UndoCommand/addterminaltostripcommand.h>
#include <TerminalStrip/UndoCommand/changeterminalstripdata.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <ElementsCollection/elementslocation.h>
#include <ElementsCollection/xmlelementcollection.h>
#include <bordertitleblock.h>
#include <titleblockproperties.h>
#include <diagram.h>
#include <diagramevent/diagrameventaddmacro.h>
#include <diagramevent/diagrameventinterface.h>
#include <factory/elementfactory.h>
#include <qetgraphicsitem/element.h>
#include <qetgraphicsitem/terminalelement.h>
#include <qetinformation.h>
#include <qetproject.h>
#include <projectview.h>

#include <QComboBox>
#include <QDomDocument>
#include <QGraphicsSceneMouseEvent>
#include <QImage>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMimeData>
#include <QPushButton>
#include <QScopedPointer>
#include <QSpinBox>
#include <QToolButton>
#include <QTreeWidget>
#include <QUndoStack>

class tst_terminalnavigator : public QObject
{
	Q_OBJECT

	Diagram *freshDiagram()
	{
		auto *editor_ = QetAppTest::editor();
		if (!editor_) {
			return nullptr;
		}
		editor_->newProject();
		QCoreApplication::processEvents();
		ProjectView *project_view_ = editor_->currentProjectView();
		DiagramView *view_ = project_view_ ? project_view_->currentDiagram() : nullptr;
		if (!view_) {
			view_ = QetAppTest::view();
		}
		return view_ ? view_->diagram() : nullptr;
	}

	QSharedPointer<RealTerminal> spare(const QString &label,
									   ElementData::TerminalForm form = ElementData::TFormFeedThrough2)
	{
		ElementData data_;
		data_.setTerminalType(ElementData::TTGeneric);
		data_.setTerminalFunction(ElementData::TFGeneric);
		data_.setTerminalForm(form);
		data_.m_informations.addValue(QStringLiteral("label"), label);
		data_.m_informations.addValue(RealTerminal::sectionInfoKey(), QStringLiteral("2.5"));
		data_.m_informations.addValue(RealTerminal::widthInfoKey(), QStringLiteral("5.2"));
		return RealTerminal::createSpare(data_);
	}

	TerminalStrip *makeStrip(QETProject *project, const QStringList &labels,
							 const QString &name = QStringLiteral("X1"))
	{
		QVector<QSharedPointer<RealTerminal>> spares_;
		for (const auto &label_ : labels) {
			spares_ << spare(label_);
		}
		auto *command_ = new CreateTerminalCommand(project, QStringLiteral("Plant"),
												   QStringLiteral("Loc"), name, spares_);
		project->undoStack()->push(command_);
		return command_->terminalStrip();
	}

	Element *drawnTerminal(Diagram *diagram, const QString &label, const QPointF &pos)
	{
		auto *collection_ = diagram->project()->embeddedElementCollection();
		const QString path_ = QStringLiteral("testterm.elmt");
		if (!collection_->exist(QStringLiteral("import/") + path_)) {
			QDomDocument definition_;
			if (!definition_.setContent(QString(
					R"(<definition type="element" link_type="terminal" uuid="{71111111-1111-4111-8111-111111111111}" width="20" height="40" hotspot_x="10" hotspot_y="20">
<names><name lang="en">Test terminal</name></names>
<kindInformations><kindInformation name="type">generic</kindInformation><kindInformation name="function">generic</kindInformation><kindInformation name="form">feed_through_2</kindInformation></kindInformations>
<description><line x1="0" y1="-10" x2="0" y2="10"/>
<terminal x="0" y="-20" orientation="n" uuid="{72222222-2222-4222-8222-222222222222}"/><terminal x="0" y="20" orientation="s" uuid="{73333333-3333-4333-8333-333333333333}"/>
</description></definition>)"))) {
				return nullptr;
			}
			if (!collection_->addElementDefinition(QStringLiteral("import"),
												  QStringLiteral("testterm"),
												  definition_.documentElement())) {
				return nullptr;
			}
		}
		int state_ = 0;
		Element *element_ = ElementFactory::Instance()->createElement(
			ElementsLocation(QStringLiteral("embed://import/testterm.elmt"), diagram->project()),
			nullptr, &state_);
		if (state_ || !element_) {
			return nullptr;
		}
		diagram->addItem(element_);
		element_->setPos(pos);
		auto info_ = element_->elementInformations();
		info_.addValue(QStringLiteral("label"), label);
		element_->setElementInformations(info_);
		return element_;
	}

	QSharedPointer<RealTerminal> bindDrawn(TerminalStrip *strip,
										   const QSharedPointer<PhysicalTerminal> &block,
										   const QSharedPointer<RealTerminal> &reserve,
										   Element *element)
	{
		TerminalNavigator::applyDataToElement(element, reserve->spareData());
		const auto drawn_ = qobject_cast<TerminalElement *>(element)->realTerminal();
		strip->replaceRealTerminal(reserve, drawn_);
		Q_UNUSED(block)
		return drawn_;
	}

	static QTreeWidgetItem *findItem(QTreeWidget *tree, const QString &text)
	{
		QList<QTreeWidgetItem *> stack_;
		for (int i = 0 ; i < tree->topLevelItemCount() ; ++i) {
			stack_ << tree->topLevelItem(i);
		}
		while (!stack_.isEmpty()) {
			QTreeWidgetItem *item_ = stack_.takeLast();
			if (item_->text(0).contains(text)) {
				return item_;
			}
			for (int i = 0 ; i < item_->childCount() ; ++i) {
				stack_ << item_->child(i);
			}
		}
		return nullptr;
	}

  private slots:
	void initTestCase()
	{
		QVERIFY(QetAppTest::editor() || QetAppTest::view());
		QVERIFY(QetAppTest::diagram());
	}

	void spareTerminalKeepsForm()
	{
		auto reserve_ = spare(QStringLiteral("X1:1"), ElementData::TFormFeedThrough4);
		QCOMPARE(int(reserve_->terminalData().terminalForm()), int(ElementData::TFormFeedThrough4));
		auto data_ = reserve_->spareData();
		data_.setTerminalForm(ElementData::TFormPluggable);
		reserve_->setSpareData(data_);
		QCOMPARE(int(reserve_->terminalData().terminalForm()), int(ElementData::TFormPluggable));

		QDomDocument document_;
		const auto xml_ = reserve_->toXml(document_);
		const auto reloaded_ = RealTerminal::spareFromXml(xml_);
		QVERIFY(reloaded_);
		QCOMPARE(int(reloaded_->terminalData().terminalForm()), int(ElementData::TFormPluggable));
		QCOMPARE(reloaded_->label(), QStringLiteral("X1:1"));
	}

	void createTerminalCommandUndoRedo()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		const int stack_before_ = project_->undoStack()->count();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")});
		QVERIFY(strip_);
		QCOMPARE(project_->terminalStrip().size(), 1);
		QCOMPARE(strip_->physicalTerminalCount(), 2);
		QVERIFY(strip_->physicalTerminal(0)->realTerminal(0)->isSpare());
		QCOMPARE(project_->undoStack()->count(), stack_before_ + 1);

		project_->undoStack()->undo();
		QVERIFY(project_->terminalStrip().isEmpty());
		project_->undoStack()->redo();
		QCOMPARE(project_->terminalStrip().size(), 1);
		QCOMPARE(project_->terminalStrip().first()->physicalTerminalCount(), 2);
	}

	void placeTerminalSwapsAndKeepsPlace()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")});
		QVERIFY(strip_);
		const auto block_ = strip_->physicalTerminal(0);
		const auto reserve_ = block_->realTerminal(0);
		const auto reserve_uuid_ = reserve_->elementUuid();
		QVERIFY(strip_->setBridge(strip_->realTerminals()));

		Element *element_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(100, 100));
		QVERIFY(element_);
		TerminalNavigator::applyDataToElement(element_, reserve_->spareData());
		const auto drawn_ = qobject_cast<TerminalElement *>(element_)->realTerminal();
		QVERIFY(drawn_);

		auto *command_ = new PlaceTerminalCommand(strip_, reserve_, drawn_);
		project_->undoStack()->push(command_);
		QCOMPARE(strip_->physicalTerminal(0)->realTerminal(0), drawn_);
		QVERIFY(!strip_->physicalTerminal(0)->realTerminal(0)->isSpare());
		QVERIFY(!TerminalNavigator::realTerminalForUuid(project_, reserve_uuid_));
		QVERIFY(strip_->isBridged(drawn_));
		QCOMPARE(drawn_->label(), QStringLiteral("X1:1"));

		project_->undoStack()->undo();
		QCOMPARE(strip_->physicalTerminal(0)->realTerminal(0), reserve_);
		QVERIFY(strip_->physicalTerminal(0)->realTerminal(0)->isSpare());
		QVERIFY(strip_->isBridged(reserve_));
		QVERIFY(TerminalNavigator::realTerminalForUuid(project_, reserve_uuid_));
		QVERIFY(strip_->physicalTerminal(0)->realTerminals().contains(reserve_));

		project_->undoStack()->redo();
		QCOMPARE(strip_->physicalTerminal(0)->realTerminal(0), drawn_);
		QVERIFY(strip_->isBridged(drawn_));
	}

	void detachKeepsReserveAndBridges()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")});
		QVERIFY(strip_);
		const auto block_ = strip_->physicalTerminal(0);
		const auto reserve_ = block_->realTerminal(0);
		QVERIFY(strip_->setBridge(strip_->realTerminals()));

		Element *element_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(120, 120));
		QVERIFY(element_);
		const auto drawn_ = bindDrawn(strip_, block_, reserve_, element_);
		QVERIFY(drawn_);
		QVERIFY(strip_->isBridged(drawn_));
		QVERIFY(TerminalNavigator::hasDrawing(block_));

		auto *command_ = new DetachTerminalCommand(strip_, block_);
		project_->undoStack()->push(command_);
		const auto detached_ = strip_->physicalTerminal(0)->realTerminal(0);
		QVERIFY(detached_);
		QVERIFY(detached_->isSpare());
		QCOMPARE(detached_->label(), QStringLiteral("X1:1"));
		QCOMPARE(int(detached_->terminalData().terminalForm()), int(ElementData::TFormFeedThrough2));
		QCOMPARE(detached_->terminalData().m_informations.value(RealTerminal::sectionInfoKey()).toString(),
				 QStringLiteral("2.5"));
		QVERIFY(!diagram_->elements().contains(element_));
		QVERIFY(strip_->isBridged(detached_));
		QVERIFY(!strip_->isBridged(drawn_));

		project_->undoStack()->undo();
		QCOMPARE(strip_->physicalTerminal(0)->realTerminal(0), drawn_);
		QVERIFY(diagram_->elements().contains(element_));
		QVERIFY(strip_->isBridged(drawn_));

		project_->undoStack()->redo();
		QVERIFY(strip_->physicalTerminal(0)->realTerminal(0)->isSpare());
		QVERIFY(!diagram_->elements().contains(element_));
	}

	void removeDeletesCompletely()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")});
		QVERIFY(strip_);
		const auto block_ = strip_->physicalTerminal(0);
		const auto reserve_ = block_->realTerminal(0);
		Element *element_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(140, 140));
		QVERIFY(element_);
		const auto drawn_ = bindDrawn(strip_, block_, reserve_, element_);
		QVERIFY(drawn_);

		auto *command_ = new RemoveTerminalCommand(strip_, block_);
		project_->undoStack()->push(command_);
		QCOMPARE(strip_->physicalTerminalCount(), 1);
		QVERIFY(!diagram_->elements().contains(element_));
		QVERIFY(!strip_->realTerminals().contains(drawn_));
		QVERIFY(!TerminalNavigator::realTerminalForUuid(project_, drawn_->elementUuid()));

		project_->undoStack()->undo();
		QCOMPARE(strip_->physicalTerminalCount(), 2);
		QVERIFY(strip_->realTerminals().contains(drawn_));
		QVERIFY(diagram_->elements().contains(element_));

		project_->undoStack()->redo();
		QCOMPARE(strip_->physicalTerminalCount(), 1);
		QVERIFY(!diagram_->elements().contains(element_));
	}

	void numberingIncludesReserveAndSkipsLocked()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:5")});
		QVERIFY(strip_);
		const auto block0_ = strip_->physicalTerminal(0);
		const auto reserve_ = block0_->realTerminal(0);

			//Two more physical terminals: one drawn locked, one drawn free
		Element *first_ = drawnTerminal(diagram_, QStringLiteral("X1:7"), QPointF(100, 100));
		Element *second_ = drawnTerminal(diagram_, QStringLiteral("X1:3"), QPointF(200, 100));
		QVERIFY(first_ && second_);
		strip_->addTerminal(first_);
		strip_->addTerminal(second_);
		QCOMPARE(strip_->physicalTerminalCount(), 3);

		auto info_ = first_->elementInformations();
		info_.addValue(QStringLiteral("auto_num_locked"), QStringLiteral("true"));
		first_->setElementInformations(info_);

		TerminalNumbering::Options options_;
		options_.start = 1;
		options_.step = 1;
		options_.digits = 2;
		options_.order = TerminalNumbering::Order::PlanX;
		const auto targets_ = strip_->realTerminals();
		const auto preview_ = TerminalNumbering::preview(targets_, options_);
		QCOMPARE(preview_.size(), 3);
		int skipped_ = 0;
		for (const auto &entry_ : preview_) {
			if (entry_.skipped) {
				++skipped_;
			}
		}
		QCOMPARE(skipped_, 1);

		auto *command_ = TerminalNumbering::buildCommand(project_, targets_, options_);
		QVERIFY(command_);
		project_->undoStack()->push(command_);
		QCOMPARE(first_->actualLabel(), QStringLiteral("X1:7"));
		QCOMPARE(second_->actualLabel(), QStringLiteral("X1:01"));
		QCOMPARE(reserve_->label(), QStringLiteral("X1:02"));

		project_->undoStack()->undo();
		QCOMPARE(first_->actualLabel(), QStringLiteral("X1:7"));
		QCOMPARE(second_->actualLabel(), QStringLiteral("X1:3"));
		QCOMPARE(reserve_->label(), QStringLiteral("X1:5"));
	}

	void dockFollowsProjectChanges()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")});
		QVERIFY(strip_);

		TerminalNavigatorDockWidget dock_;
		dock_.setProject(project_);
		auto *tree_ = dock_.findChild<QTreeWidget *>();
		QVERIFY(tree_);
		QTRY_VERIFY(findItem(tree_, QStringLiteral("X1:1")) != nullptr);
		QVERIFY(findItem(tree_, QStringLiteral("X1:2")));

			//A new terminal in the same strip appears
		QSharedPointer<RealTerminal> extra_ = spare(QStringLiteral("X1:3"));
		project_->undoStack()->push(new AddSpareTerminalsCommand(strip_, -1, {extra_}));
		QTRY_VERIFY(findItem(tree_, QStringLiteral("X1:3")) != nullptr);

			//Changing a reserve terminal's label
		auto data_ = extra_->spareData();
		data_.m_informations.addValue(QStringLiteral("label"), QStringLiteral("X1:9"));
		project_->undoStack()->push(new ChangeSpareTerminalDataCommand(extra_, data_));
		QTRY_VERIFY(findItem(tree_, QStringLiteral("X1:9")) != nullptr);
		QVERIFY(!findItem(tree_, QStringLiteral("X1:3")));

			//Undo reaches the navigator
		project_->undoStack()->undo();
		QTRY_VERIFY(findItem(tree_, QStringLiteral("X1:3")) != nullptr);
		QVERIFY(!findItem(tree_, QStringLiteral("X1:9")));

			//Renaming the strip
		strip_->setName(QStringLiteral("Y1"));
		QTRY_VERIFY(findItem(tree_, QStringLiteral("Y1")) != nullptr);

			//Removing a terminal from the strip through the navigator's command
		const auto block_ = strip_->physicalTerminal(0);
		project_->undoStack()->push(new RemoveTerminalCommand(strip_, block_));
		QTRY_VERIFY(findItem(tree_, QStringLiteral("X1:1")) == nullptr);
		QVERIFY(findItem(tree_, QStringLiteral("X1:2")));
		project_->undoStack()->undo();
		QTRY_VERIFY(findItem(tree_, QStringLiteral("X1:1")) != nullptr);

		dock_.setProject(nullptr);
	}

	void propertiesWidgetAppliesExistingKeys()
	{
		ElementData base_;
		base_.setTerminalForm(ElementData::TFormNone);
		TerminalNavigatorPropertiesWidget widget_;
		widget_.setData(spare(QStringLiteral("X1:1"))->spareData());

		auto *form_cb_ = widget_.findChild<QComboBox *>(QStringLiteral("terminal_form"));
		QVERIFY(form_cb_);
		form_cb_->setCurrentIndex(form_cb_->findData(ElementData::TFormMultiLevel));
		auto *label_edit_ = widget_.findChild<QLineEdit *>(QStringLiteral("label_edit"));
		QVERIFY(label_edit_);
		label_edit_->setText(QStringLiteral("X2:4"));
		auto *catalog_cb_ = widget_.findChild<QComboBox *>(QStringLiteral("terminal_catalog_entry"));
		QVERIFY(catalog_cb_);
		const int catalog_index_ = catalog_cb_->findData(QStringLiteral("Phoenix Contact ST 4"));
		QVERIFY(catalog_index_ >= 0);
		catalog_cb_->setCurrentIndex(catalog_index_);
			//Selecting a catalog product fills section, width and manufacturer
		auto *manufacturer_cb_ = widget_.findChild<QComboBox *>(QStringLiteral("terminal_manufacturer"));
		QVERIFY(manufacturer_cb_);
		QCOMPARE(manufacturer_cb_->currentText(), QStringLiteral("Phoenix Contact"));

		const auto result_ = widget_.apply(base_, true);
		QCOMPARE(int(result_.terminalForm()), int(ElementData::TFormMultiLevel));
		QCOMPARE(result_.m_informations.value(QStringLiteral("label")).toString(), QStringLiteral("X2:4"));
		QCOMPARE(result_.m_informations.value(RealTerminal::catalogEntryInfoKey()).toString(),
				 QStringLiteral("Phoenix Contact ST 4"));
		QCOMPARE(result_.m_informations.value(QETInformation::ELMT_MANUFACTURER).toString(),
				 QStringLiteral("Phoenix Contact"));
		QVERIFY(result_.m_informations.value(RealTerminal::sectionInfoKey()).toDouble() > 0);
		QVERIFY(result_.m_informations.value(RealTerminal::widthInfoKey()).toDouble() > 0);

		const auto spare_ = RealTerminal::createSpare(result_);
		QCOMPARE(int(spare_->terminalData().terminalForm()), int(ElementData::TFormMultiLevel));
		QCOMPARE(spare_->label(), QStringLiteral("X2:4"));
	}

	void dropPlacementDrawsReserveTerminal()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1")});
		QVERIFY(strip_);
		const auto reserve_ = strip_->physicalTerminal(0)->realTerminal(0);
		QVERIFY(reserve_->isSpare());
		const auto reserve_uuid_ = reserve_->elementUuid();
		const QPointF pos_(160, 160);

		QVERIFY(TerminalNavigator::startTerminalPlacement(
			diagram_, {reserve_uuid_}, pos_));
		DiagramEventInterface *iface_ = diagram_->eventInterface();
		QVERIFY(iface_);

		QGraphicsSceneMouseEvent move_(QEvent::GraphicsSceneMouseMove);
		move_.setScenePos(pos_);
		move_.setButtons(Qt::NoButton);
		iface_->mouseMoveEvent(&move_);

		QGraphicsSceneMouseEvent release_(QEvent::GraphicsSceneMouseRelease);
		release_.setScenePos(pos_);
		release_.setButton(Qt::LeftButton);
		release_.setButtons(Qt::LeftButton);
		release_.setModifiers(Qt::NoModifier);
		iface_->mouseReleaseEvent(&release_);
		QCoreApplication::processEvents();

		const auto placed_real_ = strip_->physicalTerminal(0)->realTerminal(0);
		QVERIFY(placed_real_);
		QVERIFY(placed_real_ != reserve_);
		QVERIFY(!placed_real_->isSpare());
		QVERIFY(!reserve_->physicalTerminal());
		Element *placed_element_ = placed_real_->element();
		QVERIFY(placed_element_);
		QVERIFY(diagram_->elements().contains(placed_element_));
		QCOMPARE(placed_real_->label(), QStringLiteral("X1:1"));
		QCOMPARE(int(placed_real_->terminalData().terminalForm()), int(ElementData::TFormFeedThrough2));
		QCOMPARE(placed_real_->terminalData().m_informations.value(RealTerminal::sectionInfoKey()).toString(),
				 QStringLiteral("2.5"));
		QVERIFY(!strip_->isBridged(placed_real_));

		project_->undoStack()->undo();
		QCOMPARE(strip_->physicalTerminal(0)->realTerminal(0), reserve_);
		QVERIFY(strip_->physicalTerminal(0)->realTerminal(0)->isSpare());
		QVERIFY(!diagram_->elements().contains(placed_element_));

		project_->undoStack()->redo();
		QCOMPARE(strip_->physicalTerminal(0)->realTerminal(0), placed_real_);
		QVERIFY(!strip_->physicalTerminal(0)->realTerminal(0)->isSpare());
		QVERIFY(diagram_->elements().contains(placed_element_));
	}

	void multipleTerminalsPlaceInSequence()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"),
													 QStringLiteral("X1:2"),
													 QStringLiteral("X1:3")});
		QVERIFY(strip_);
		const auto first_ = strip_->physicalTerminal(0)->realTerminal(0);
		const auto second_ = strip_->physicalTerminal(1)->realTerminal(0);
		const auto third_ = strip_->physicalTerminal(2)->realTerminal(0);
		QVERIFY(first_ && second_ && third_);
		const QVector<QUuid> uuids_{first_->elementUuid(),
									second_->elementUuid(),
									third_->elementUuid()};
		const QList<QPointF> positions_{QPointF(120, 120),
										QPointF(220, 120),
										QPointF(320, 120)};
		const int stack_before_ = project_->undoStack()->count();
		QVERIFY(TerminalNavigator::startTerminalPlacement(diagram_, uuids_, positions_.first()));
		QVERIFY(diagram_->eventInterface());

		auto click_ = [diagram_](DiagramEventInterface *iface_, const QPointF &pos_) {
			QGraphicsSceneMouseEvent move_(QEvent::GraphicsSceneMouseMove);
			move_.setScenePos(pos_);
			move_.setButtons(Qt::NoButton);
			iface_->mouseMoveEvent(&move_);
			QGraphicsSceneMouseEvent release_(QEvent::GraphicsSceneMouseRelease);
			release_.setScenePos(pos_);
			release_.setButton(Qt::LeftButton);
			release_.setButtons(Qt::LeftButton);
			release_.setModifiers(Qt::NoModifier);
			iface_->mouseReleaseEvent(&release_);
			QCoreApplication::processEvents();
		};

		click_(diagram_->eventInterface(), positions_.at(0));
		QVERIFY(diagram_->eventInterface());
		QVERIFY(diagram_->eventInterface()->isRunning());
		const auto placed_first_ = strip_->physicalTerminal(0)->realTerminal(0);
		QVERIFY(placed_first_ != first_);
		QVERIFY(!placed_first_->isSpare());
		QVERIFY(placed_first_->element());
		QVERIFY(second_->isSpare());
		QCOMPARE(project_->undoStack()->count(), stack_before_ + 1);

		click_(diagram_->eventInterface(), positions_.at(1));
		QVERIFY(diagram_->eventInterface());
		QVERIFY(diagram_->eventInterface()->isRunning());
		const auto placed_second_ = strip_->physicalTerminal(1)->realTerminal(0);
		QVERIFY(placed_second_ != second_);
		QVERIFY(!placed_second_->isSpare());
		QVERIFY(placed_second_->element());
		QVERIFY(third_->isSpare());
		QCOMPARE(project_->undoStack()->count(), stack_before_ + 2);

		click_(diagram_->eventInterface(), positions_.at(2));
		QVERIFY(!diagram_->eventInterface());
		const auto placed_third_ = strip_->physicalTerminal(2)->realTerminal(0);
		QVERIFY(placed_third_ != third_);
		QVERIFY(!placed_third_->isSpare());
		QVERIFY(placed_third_->element());
		QCOMPARE(project_->undoStack()->count(), stack_before_ + 3);
		QCOMPARE(diagram_->elements().size(), 3);

		project_->undoStack()->undo();
		QCOMPARE(strip_->physicalTerminal(2)->realTerminal(0), third_);
		QVERIFY(strip_->physicalTerminal(2)->realTerminal(0)->isSpare());
		QVERIFY(!placed_second_->isSpare());
		QCOMPARE(diagram_->elements().size(), 2);
	}

	void navigatorMultiSelectionStaysInOneStrip()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		QVERIFY(makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")},
						  QStringLiteral("X1")));
		QVERIFY(makeStrip(project_, {QStringLiteral("X2:1")}, QStringLiteral("X2")));
		TerminalNavigatorDockWidget dock_;
		dock_.setProject(project_);
		auto *tree_ = dock_.findChild<QTreeWidget *>();
		QVERIFY(tree_);
		QTreeWidgetItem *item1_ = nullptr;
		QTreeWidgetItem *item2_ = nullptr;
		QTreeWidgetItem *item3_ = nullptr;
		QTRY_VERIFY((item1_ = findItem(tree_, QStringLiteral("X1:1"))) != nullptr);
		QTRY_VERIFY((item2_ = findItem(tree_, QStringLiteral("X1:2"))) != nullptr);
		QTRY_VERIFY((item3_ = findItem(tree_, QStringLiteral("X2:1"))) != nullptr);

		tree_->setCurrentItem(item1_, 0, QItemSelectionModel::NoUpdate);
		item1_->setSelected(true);
		tree_->setCurrentItem(item2_, 0, QItemSelectionModel::NoUpdate);
		item2_->setSelected(true);
		QCOMPARE(tree_->selectedItems().size(), 2);

			//Adding a terminal of another group keeps only the new one
		tree_->setCurrentItem(item3_, 0, QItemSelectionModel::NoUpdate);
		item3_->setSelected(true);
		QCOMPARE(tree_->selectedItems().size(), 1);
		QVERIFY(item3_->isSelected());
		QVERIFY(!item1_->isSelected());
		QVERIFY(!item2_->isSelected());
		dock_.setProject(nullptr);
	}

	void dropDrawnTerminalAddsAnotherDrawing()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1")});
		QVERIFY(strip_);
		const auto block_ = strip_->physicalTerminal(0);
		const auto reserve_ = block_->realTerminal(0);
		Element *head_element_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(100, 100));
		QVERIFY(head_element_);
		const auto head_real_ = bindDrawn(strip_, block_, reserve_, head_element_);
		QVERIFY(head_real_);
		QCOMPARE(block_->realTerminalCount(), 1);
		QVERIFY(block_->joinedDrawings().isEmpty());

		const QPointF pos_(260, 100);
		QVERIFY(TerminalNavigator::startTerminalPlacement(
			diagram_, {head_real_->elementUuid()}, pos_));
		DiagramEventInterface *iface_ = diagram_->eventInterface();
		QVERIFY(iface_);
		QGraphicsSceneMouseEvent move_(QEvent::GraphicsSceneMouseMove);
		move_.setScenePos(pos_);
		move_.setButtons(Qt::NoButton);
		iface_->mouseMoveEvent(&move_);
		QGraphicsSceneMouseEvent release_(QEvent::GraphicsSceneMouseRelease);
		release_.setScenePos(pos_);
		release_.setButton(Qt::LeftButton);
		release_.setButtons(Qt::LeftButton);
		release_.setModifiers(Qt::NoModifier);
		iface_->mouseReleaseEvent(&release_);
		QCoreApplication::processEvents();

		QCOMPARE(strip_->physicalTerminalCount(), 1);
		QCOMPARE(block_->realTerminalCount(), 1);
		QCOMPARE(block_->joinedDrawings().size(), 1);
		const auto drawing_ = block_->joinedDrawings().first().drawing;
		QVERIFY(drawing_);
		QVERIFY(drawing_ != head_real_);
		QVERIFY(drawing_->isJoinedDrawing());
		QCOMPARE(drawing_->blockHead(), head_real_);
		QVERIFY(drawing_->element());
		QVERIFY(diagram_->elements().contains(drawing_->element()));
		QCOMPARE(diagram_->elements().size(), 2);
		QCOMPARE(drawing_->label(), QStringLiteral("X1:1"));
		Element *drawing_element_ = drawing_->element();

		project_->undoStack()->undo();
		QCOMPARE(strip_->physicalTerminalCount(), 1);
		QVERIFY(block_->joinedDrawings().isEmpty());
		QVERIFY(!diagram_->elements().contains(drawing_element_));
		QCOMPARE(diagram_->elements().size(), 1);

		project_->undoStack()->redo();
		QCOMPARE(block_->joinedDrawings().size(), 1);
		QVERIFY(diagram_->elements().contains(drawing_element_));
		QCOMPARE(diagram_->elements().size(), 2);
	}

	void iconsCarryPropertyColourAndTooltipIsATable()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		auto reserve_ = spare(QStringLiteral("X1:1"));
		auto data_ = reserve_->spareData();
		data_.m_informations.addValue(RealTerminal::colorInfoKey(), QStringLiteral("#d32f2f"));
		reserve_->setSpareData(data_);

		auto *command_ = new CreateTerminalCommand(
			project_, QStringLiteral("Plant"), QStringLiteral("Loc"),
			QStringLiteral("X1"), {reserve_});
		project_->undoStack()->push(command_);
		QVERIFY(command_->terminalStrip());

		TerminalNavigatorDockWidget dock_;
		dock_.setProject(project_);
		auto *tree_ = dock_.findChild<QTreeWidget *>();
		QVERIFY(tree_);
		QTreeWidgetItem *item_ = nullptr;
		QTRY_VERIFY((item_ = findItem(tree_, QStringLiteral("X1:1"))) != nullptr);
		QCOMPARE(item_->text(0), QStringLiteral("X1:1"));
		QVERIFY(!item_->text(0).contains(QStringLiteral("(spare)")));
		QVERIFY(item_->toolTip(0).contains(QStringLiteral("<table")));
		QVERIFY(!item_->toolTip(0).contains(QStringLiteral("border=")));
		QVERIFY(item_->toolTip(0).contains(QStringLiteral("X1:1")));
		QVERIFY(item_->toolTip(0).contains(QStringLiteral("Reserve terminal")));

			//The reserve symbol carries the colour of the terminal
		const QIcon icon_ = item_->icon(0);
		QVERIFY(!icon_.isNull());
		const QImage image_ = icon_.pixmap(16, 16).toImage();
		QVERIFY(!image_.isNull());
		bool found_red_ = false;
		for (int y_ = 0 ; y_ < image_.height() && !found_red_ ; ++y_) {
			for (int x_ = 0 ; x_ < image_.width() ; ++x_) {
				const QColor color_ = image_.pixelColor(x_, y_);
				if (color_.alpha() > 0 && color_.red() > 150
					&& color_.red() > color_.green() * 2) {
					found_red_ = true;
					break;
				}
			}
		}
		QVERIFY(found_red_);

			//Drawn and reserve symbols differ
		const QImage drawn_ = TerminalIcons::terminal(QColor(QStringLiteral("#d32f2f")),
													  QColor(), false)
				.pixmap(16, 16).toImage();
		QVERIFY(drawn_ != image_);

			//Without a colour the symbol uses a neutral palette tone, not blue
		const QImage neutral_ = TerminalIcons::terminal(QColor(), QColor(), false)
				.pixmap(16, 16).toImage();
		QVERIFY(!neutral_.isNull());
		for (int y_ = 0 ; y_ < neutral_.height() ; ++y_) {
			for (int x_ = 0 ; x_ < neutral_.width() ; ++x_) {
				const QColor color_ = neutral_.pixelColor(x_, y_);
				if (color_.alpha() == 0) {
					continue;
				}
				QVERIFY2(!(color_.blue() > color_.red() + 40
						   && color_.blue() > color_.green() + 40),
						 "uncoloured terminal icon must not fall back to highlight blue");
			}
		}

		const QImage unfold_icon_ = TerminalIcons::expand().pixmap(16, 16).toImage();
		const QImage fold_icon_ = TerminalIcons::collapse().pixmap(16, 16).toImage();
		QVERIFY(!unfold_icon_.isNull() && !fold_icon_.isNull());
		QVERIFY(unfold_icon_ != fold_icon_);

			//The toolbar buttons have visible text and icons
		auto *unfold_button_ = dock_.findChild<QToolButton *>(QStringLiteral("m_unfold_button"));
		QVERIFY(unfold_button_);
		QCOMPARE(unfold_button_->text(), QStringLiteral("Unfold"));
		QVERIFY(!unfold_button_->icon().isNull());
		auto *fold_button_ = dock_.findChild<QToolButton *>(QStringLiteral("m_fold_button"));
		QVERIFY(fold_button_);
		QCOMPARE(fold_button_->text(), QStringLiteral("Fold"));
		QVERIFY(!fold_button_->icon().isNull());
		auto *new_button_ = dock_.findChild<QToolButton *>(QStringLiteral("m_new_terminal_button"));
		QVERIFY(new_button_);
		QVERIFY(!new_button_->text().isEmpty());
		QVERIFY(!new_button_->icon().isNull());
		dock_.setProject(nullptr);
	}

	void detachDrawingKeepsOtherLevels()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"), QStringLiteral("X1:2")});
		QVERIFY(strip_);
		const auto block0_ = strip_->physicalTerminal(0);
		const auto block1_ = strip_->physicalTerminal(1);
		const auto reserve0_ = block0_->realTerminal(0);
		const auto reserve1_ = block1_->realTerminal(0);

		Element *element0_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(100, 100));
		Element *element1_ = drawnTerminal(diagram_, QStringLiteral("X1:2"), QPointF(200, 100));
		QVERIFY(element0_ && element1_);
		const auto drawn0_ = bindDrawn(strip_, block0_, reserve0_, element0_);
		const auto drawn1_ = bindDrawn(strip_, block1_, reserve1_, element1_);
		QVERIFY(drawn0_ && drawn1_);

			//Put both levels into one physical terminal
		QVERIFY(strip_->groupTerminals(block0_, {drawn1_}));
		QCOMPARE(strip_->physicalTerminalCount(), 1);
		QCOMPARE(block0_->realTerminalCount(), 2);

		auto *command_ = new DetachDrawingCommand(strip_, drawn0_);
		project_->undoStack()->push(command_);
		QCOMPARE(block0_->realTerminalCount(), 2);
		QVERIFY(block0_->realTerminals().contains(drawn1_));
		QVERIFY(!block0_->realTerminals().contains(drawn0_));
		QVERIFY(!diagram_->elements().contains(element0_));
		QVERIFY(diagram_->elements().contains(element1_));

		project_->undoStack()->undo();
		QVERIFY(block0_->realTerminals().contains(drawn0_));
		QVERIFY(block0_->realTerminals().contains(drawn1_));
		QVERIFY(diagram_->elements().contains(element0_));

		project_->undoStack()->redo();
		QVERIFY(!block0_->realTerminals().contains(drawn0_));
		QVERIFY(!diagram_->elements().contains(element0_));
		QVERIFY(diagram_->elements().contains(element1_));
	}

	void sheetPlaceAndDialogCombos()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1")},
										  QStringLiteral("Group1"));
		QVERIFY(strip_);

			//The sheet names its own installation and location
		TitleBlockProperties properties_ = diagram_->border_and_titleblock.exportTitleBlock();
		properties_.plant = QStringLiteral("SheetPlant");
		properties_.locmach = QStringLiteral("SheetLoc");
		diagram_->border_and_titleblock.importTitleBlock(properties_);

		QString message_;
		QVERIFY(TerminalNavigator::sheetDiffersFromStrip(diagram_, strip_, &message_));
		QVERIFY(message_.contains(QStringLiteral("SheetPlant")));
		QVERIFY(message_.contains(QStringLiteral("SheetLoc")));

		strip_->setInstallation(QStringLiteral("SheetPlant"));
		strip_->setLocation(QStringLiteral("SheetLoc"));
		QVERIFY(!TerminalNavigator::sheetDiffersFromStrip(diagram_, strip_, &message_));

			//The new terminal dialog offers every installation and location
			//of the project, and takes the sheet values as its preselection
		strip_->setInstallation(QStringLiteral("OtherPlant"));
		strip_->setLocation(QStringLiteral("OtherLoc"));
		NewTerminalDialog dialog_(project_, nullptr,
								  QStringLiteral("SheetPlant"),
								  QStringLiteral("SheetLoc"));
		auto *installation_cb_ = dialog_.findChild<QComboBox *>(QStringLiteral("installation_combo"));
		auto *location_cb_ = dialog_.findChild<QComboBox *>(QStringLiteral("location_combo"));
		QVERIFY(installation_cb_ && location_cb_);
		QVERIFY(installation_cb_->findText(QStringLiteral("SheetPlant")) >= 0);
		QVERIFY(installation_cb_->findText(QStringLiteral("OtherPlant")) >= 0);
		QVERIFY(location_cb_->findText(QStringLiteral("SheetLoc")) >= 0);
		QVERIFY(location_cb_->findText(QStringLiteral("OtherLoc")) >= 0);
		QCOMPARE(installation_cb_->currentText(), QStringLiteral("SheetPlant"));
		QCOMPARE(location_cb_->currentText(), QStringLiteral("SheetLoc"));

			//A strip's values are the fallback when no explicit place is given
		NewTerminalDialog strip_dialog_(project_, nullptr, QString(), QString(), strip_);
		auto *strip_inst_cb_ = strip_dialog_.findChild<QComboBox *>(QStringLiteral("installation_combo"));
		auto *strip_loc_cb_ = strip_dialog_.findChild<QComboBox *>(QStringLiteral("location_combo"));
		QVERIFY(strip_inst_cb_ && strip_loc_cb_);
		QCOMPARE(strip_inst_cb_->currentText(), QStringLiteral("OtherPlant"));
		QCOMPARE(strip_loc_cb_->currentText(), QStringLiteral("OtherLoc"));
	}

	void editsInstallationLocationAndStripFields()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip1_ = makeStrip(project_, {QStringLiteral("X1:1")},
										   QStringLiteral("X1"));
		TerminalStrip *strip2_ = makeStrip(project_, {QStringLiteral("X2:1")},
										   QStringLiteral("X2"));
		QVERIFY(strip1_ && strip2_);
		QCOMPARE(strip1_->installation(), QStringLiteral("Plant"));
		QCOMPARE(strip2_->installation(), QStringLiteral("Plant"));

		TerminalNavigator::renameInstallation(project_, QStringLiteral("Plant"),
											  QStringLiteral("NewPlant"));
		QCOMPARE(strip1_->installation(), QStringLiteral("NewPlant"));
		QCOMPARE(strip2_->installation(), QStringLiteral("NewPlant"));
		project_->undoStack()->undo();
		QCOMPARE(strip1_->installation(), QStringLiteral("Plant"));
		QCOMPARE(strip2_->installation(), QStringLiteral("Plant"));
		project_->undoStack()->redo();
		QCOMPARE(strip1_->installation(), QStringLiteral("NewPlant"));

		TerminalNavigator::renameLocation(project_, QStringLiteral("NewPlant"),
										  QStringLiteral("Loc"),
										  QStringLiteral("NewLoc"));
		QCOMPARE(strip1_->location(), QStringLiteral("NewLoc"));
		QCOMPARE(strip2_->location(), QStringLiteral("NewLoc"));
		project_->undoStack()->undo();
		QCOMPARE(strip1_->location(), QStringLiteral("Loc"));

		TerminalStripEditDialog dialog_(strip1_->data());
		auto *name_edit_ = dialog_.findChild<QLineEdit *>(QStringLiteral("strip_name"));
		auto *location_edit_ = dialog_.findChild<QLineEdit *>(QStringLiteral("strip_location"));
		auto *comment_edit_ = dialog_.findChild<QLineEdit *>(QStringLiteral("strip_comment"));
		QVERIFY(name_edit_ && location_edit_ && comment_edit_);
		name_edit_->setText(QStringLiteral("Y1"));
		location_edit_->setText(QStringLiteral("Elsewhere"));
		comment_edit_->setText(QStringLiteral("Note"));
		const TerminalStripData new_data_ = dialog_.applyTo(strip1_->data());
		project_->undoStack()->push(new ChangeTerminalStripData(strip1_, new_data_));
		QCOMPARE(strip1_->name(), QStringLiteral("Y1"));
		QCOMPARE(strip1_->location(), QStringLiteral("Elsewhere"));
		QCOMPARE(strip1_->comment(), QStringLiteral("Note"));
		project_->undoStack()->undo();
		QCOMPARE(strip1_->name(), QStringLiteral("X1"));
		QCOMPARE(strip1_->location(), QStringLiteral("Loc"));
	}

	void terminalSymbolDefaultsAndChoice()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();

		const ElementsLocation default_symbol_ = TerminalNavigator::ensureTerminalSymbol(project_);
		QVERIFY(TerminalNavigator::isTerminalElementLocation(default_symbol_));
		const QDomElement definition_ = default_symbol_.xml();
		const QDomElement description_ = definition_.firstChildElement(QStringLiteral("description"));
		QVERIFY(!description_.firstChildElement(QStringLiteral("ellipse")).isNull());
		QVERIFY(!description_.firstChildElement(QStringLiteral("dynamic_text")).isNull());
		QVERIFY(!description_.firstChildElement(QStringLiteral("terminal")).isNull());
		QCOMPARE(TerminalNavigator::terminalSymbolFor(project_).collectionPath(),
				 default_symbol_.collectionPath());

			//Choosing a terminal element of the project overrides the default
		Element *term_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(100, 100));
		QVERIFY(term_);
		const ElementsLocation chosen_(QStringLiteral("embed://import/testterm.elmt"), project_);
		QVERIFY(TerminalNavigator::isTerminalElementLocation(chosen_));
		project_->setTerminalNavigatorElement(chosen_.collectionPath());
		QCOMPARE(project_->terminalNavigatorElement(), chosen_.collectionPath());
		QCOMPARE(TerminalNavigator::terminalSymbolFor(project_).collectionPath(),
				 chosen_.collectionPath());

			//A global default is used when the project chose none
		project_->setTerminalNavigatorElement(QString());
		TerminalNavigator::setGlobalTerminalElementPath(chosen_.collectionPath());
		QCOMPARE(TerminalNavigator::globalTerminalElementPath(), chosen_.collectionPath());
		QCOMPARE(TerminalNavigator::terminalSymbolFor(project_).collectionPath(),
				 chosen_.collectionPath());
		TerminalNavigator::setGlobalTerminalElementPath(QString());
		QCOMPARE(TerminalNavigator::terminalSymbolFor(project_).collectionPath(),
				 default_symbol_.collectionPath());

			//The chosen element survives the project XML
		project_->setTerminalNavigatorElement(chosen_.collectionPath());
		const QDomDocument document_ = project_->toXml();
		const QDomElement nav_ = document_.documentElement()
				.firstChildElement(QStringLiteral("terminal_navigator"));
		QCOMPARE(nav_.attribute(QStringLiteral("terminal_element")),
				 chosen_.collectionPath());
		project_->setTerminalNavigatorElement(QString());

			//The new terminal dialog and the settings widget offer the used
			//terminal elements and the default, and a choice changes the
			//project symbol
		TerminalNavigator::setGlobalTerminalElementPath(QString());
		{
			NewTerminalDialog dialog_(project_);
			auto *combo_ = dialog_.findChild<QComboBox *>(
				QStringLiteral("terminal_element_combo"));
			auto *button_ = dialog_.findChild<QPushButton *>(
				QStringLiteral("terminal_element_button"));
			QVERIFY(combo_ && button_);
			QVERIFY(combo_->findData(default_symbol_.collectionPath()) >= 0);
			QVERIFY(combo_->findData(chosen_.collectionPath()) >= 0);
			const int chosen_index_ = combo_->findData(chosen_.collectionPath());
			combo_->setCurrentIndex(chosen_index_);
			QMetaObject::invokeMethod(combo_, "activated", Q_ARG(int, chosen_index_));
			QCOMPARE(project_->terminalNavigatorElement(), chosen_.collectionPath());
		}
		{
			project_->setTerminalNavigatorElement(default_symbol_.collectionPath());
			TerminalNavigatorSettingsDialog dialog_(project_);
			auto *combo_ = dialog_.settingsWidget()->findChild<QComboBox *>(
				QStringLiteral("terminal_element_combo"));
			QVERIFY(combo_);
			QCOMPARE(combo_->currentData().toString(), default_symbol_.collectionPath());
			const int chosen_index_ = combo_->findData(chosen_.collectionPath());
			QVERIFY(chosen_index_ >= 0);
			combo_->setCurrentIndex(chosen_index_);
			QMetaObject::invokeMethod(combo_, "activated", Q_ARG(int, chosen_index_));
			QCOMPARE(project_->terminalNavigatorElement(), chosen_.collectionPath());
		}
		project_->setTerminalNavigatorElement(QString());
	}

	void nextFreeNumberAndDuplicates()
	{
		Diagram *diagram_ = freshDiagram();
		QVERIFY(diagram_);
		QETProject *project_ = diagram_->project();
		TerminalStrip *strip_ = makeStrip(project_, {QStringLiteral("X1:1"),
													 QStringLiteral("X1:3"),
													 QStringLiteral("X1:10")},
										  QStringLiteral("X1"));
		QVERIFY(strip_);
		QCOMPARE(TerminalNumbering::stripForPlace(project_, QStringLiteral("Plant"),
												  QStringLiteral("Loc"),
												  QStringLiteral("X1")), strip_);
		QCOMPARE(TerminalNumbering::nextFreeNumber(project_, QStringLiteral("Plant"),
												   QStringLiteral("Loc"),
												   QStringLiteral("X1"),
												   QStringLiteral("X1:")), 11);
		QCOMPARE(TerminalNumbering::nextFreeNumber(project_, QStringLiteral("Plant"),
												   QStringLiteral("Loc"),
												   QStringLiteral("Other"),
												   QStringLiteral("X1:")), 1);
		QCOMPARE(TerminalNumbering::suggestedFreeLabel(strip_, QStringLiteral("X1:")),
				 QStringLiteral("X1:11"));

		const auto reals_ = strip_->realTerminals();
		QCOMPARE(reals_.size(), 3);
		QHash<RealTerminal *, QString> proposed_;
		proposed_.insert(reals_.at(1).data(), QStringLiteral("x1:1"));
		const auto conflicts_ = TerminalNumbering::duplicateLabels(project_, proposed_);
		QCOMPARE(conflicts_.size(), 1);
		QCOMPARE(conflicts_.first().strip, strip_);
		QCOMPARE(conflicts_.first().label.toCaseFolded(), QStringLiteral("x1:1").toCaseFolded());
		QVERIFY(TerminalNumbering::duplicateLabels(
					project_, QHash<RealTerminal *, QString>()).isEmpty());

			//The same check works from proposed element label changes
		Element *drawn_ = drawnTerminal(diagram_, QStringLiteral("X1:1"), QPointF(100, 100));
		QVERIFY(drawn_);
		const auto reserve0_ = strip_->physicalTerminal(0)->realTerminal(0);
		TerminalNavigator::applyDataToElement(drawn_, reserve0_->spareData());
		strip_->replaceRealTerminal(reserve0_,
									qobject_cast<TerminalElement *>(drawn_)->realTerminal());
		QHash<Element *, QString> proposed_elements_;
		proposed_elements_.insert(drawn_, QStringLiteral("X1:3"));
		QString suggestion_;
		const auto element_conflicts_ = TerminalNumbering::duplicateLabelsForElementChanges(
			proposed_elements_, &suggestion_);
		QCOMPARE(element_conflicts_.size(), 1);
		QCOMPARE(element_conflicts_.first().label.toCaseFolded(),
				 QStringLiteral("X1:3").toCaseFolded());
		QCOMPARE(suggestion_, QStringLiteral("X1:11"));
		const auto message_ = TerminalNumbering::duplicateLabelMessage(
			element_conflicts_, suggestion_);
		QVERIFY(message_.contains(QStringLiteral("X1:3")));
		QVERIFY(message_.contains(QStringLiteral("X1:11")));

			//The new terminal dialog starts with the next free number
		NewTerminalDialog dialog_(project_, nullptr, QStringLiteral("Plant"),
								  QStringLiteral("Loc"), strip_);
		auto *start_sb_ = dialog_.findChild<QSpinBox *>(QStringLiteral("start_number_spin"));
		auto *prefix_edit_ = dialog_.findChild<QLineEdit *>(QStringLiteral("prefix_edit"));
		QVERIFY(start_sb_ && prefix_edit_);
		QCOMPARE(start_sb_->value(), 11);
		prefix_edit_->setText(QStringLiteral("X2:"));
		QCOMPARE(start_sb_->value(), 1);
		prefix_edit_->setText(QStringLiteral("X1:"));
		QCOMPARE(start_sb_->value(), 11);
	}

	void mimeRoundTrip()
	{
		const QUuid uuid1_ = QUuid::createUuid();
		const QUuid uuid2_ = QUuid::createUuid();
		QScopedPointer<QMimeData> data_(TerminalNavigator::mimeDataForUuids({uuid1_, uuid2_}));
		QVERIFY(data_->hasFormat(TerminalNavigator::mimeType()));
		const auto read_ = TerminalNavigator::uuidsFromMimeData(data_.data());
		QCOMPARE(read_.size(), 2);
		QCOMPARE(read_.at(0), uuid1_);
		QCOMPARE(read_.at(1), uuid2_);
	}
};

QET_APP_TEST_MAIN(tst_terminalnavigator)
#include "tst_terminalnavigator.moc"
