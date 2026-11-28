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

#include "editor/ui/elementpropertieseditorwidget.h"
#include "properties/elementdata.h"

#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QtTest>

/**
	The module labels of a PLC master's display: the names the rack
	overview draws its plates with. They are edited in their own small
	table beside the entries -- every row must carry the spinner the
	dialog reads the module number back from, or the name is lost when
	the dialog is accepted.
*/
class tst_plcmodulelabels : public QObject
{
	Q_OBJECT

	ElementData plc_data() const
	{
		ElementData data;
		data.m_type = ElementData::Master;
		data.m_master_type = ElementData::PLC;
		return data;
	}

		/// The module labels table of \p widget
	static QTableWidget *labels_table(ElementPropertiesEditorWidget &widget)
	{
		for (QTableWidget *table : widget.findChildren<QTableWidget *>()) {
			if (table->columnCount() >= 2 && table->horizontalHeaderItem(0)
				&& table->horizontalHeaderItem(0)->text() == QLatin1String("Module")) {
				return table;
			}
		}
		return nullptr;
	}

		/// One of the two buttons under the module labels table
	static QPushButton *labels_button(QTableWidget *table, const QString &text)
	{
		if (!table || !table->parentWidget())
			return nullptr;
		for (QPushButton *button :
			 table->parentWidget()->findChildren<QPushButton *>()) {
			if (button->text() == text)
				return button;
		}
		return nullptr;
	}

	static QSpinBox *module_of(QTableWidget *table, int row)
	{
		return qobject_cast<QSpinBox *>(table->cellWidget(row, 0));
	}

	private slots:
		void theAddButtonMakesARowTheDialogCanRead();
		void aNewLabelSuggestsTheNextFreeModuleNumber();
		void labelsSurviveTheDialog();
		void theRemoveButtonTakesTheSelectedLabelAway();
};

/**
	Pressing + adds a row which carries the module spinner: without
	it the dialog could not read the label back and would drop it.
*/
void tst_plcmodulelabels::theAddButtonMakesARowTheDialogCanRead()
{
	ElementPropertiesEditorWidget widget(plc_data());
	QTableWidget *table = labels_table(widget);
	QPushButton *add = labels_button(table, QStringLiteral("+"));
	QVERIFY(table && add);

	add->click();
	QCOMPARE(table->rowCount(), 1);
	QVERIFY(module_of(table, 0));
	QVERIFY(table->item(0, 1));

	module_of(table, 0)->setValue(2);
	table->item(0, 1)->setText(QStringLiteral("SM 321"));

	QVERIFY(QMetaObject::invokeMethod(&widget, "on_m_buttonBox_accepted"));
	QCOMPARE(widget.editedData().plcMasterData().moduleLabels.value(2),
			 QStringLiteral("SM 321"));
}

/**
	A new label suggests the next module number no label exists for
	yet, so labels are numbered without asking.
*/
void tst_plcmodulelabels::aNewLabelSuggestsTheNextFreeModuleNumber()
{
	ElementPropertiesEditorWidget widget(plc_data());
	QTableWidget *table = labels_table(widget);
	QPushButton *add = labels_button(table, QStringLiteral("+"));
	QVERIFY(table && add);

	add->click();
	QCOMPARE(module_of(table, 0)->value(), 0);
	module_of(table, 0)->setValue(2);

	add->click();
	QCOMPARE(table->rowCount(), 2);
	QCOMPARE(module_of(table, 1)->value(), 3);
}

/**
	The labels of the data come back through the dialog: shown with
	their module numbers and, accepted, still there.
*/
void tst_plcmodulelabels::labelsSurviveTheDialog()
{
	ElementData data = plc_data();
	data.m_plc_master_data.moduleLabels.insert(0, QStringLiteral("PS 307"));
	data.m_plc_master_data.moduleLabels.insert(2, QStringLiteral("SM 321"));

	ElementPropertiesEditorWidget widget(data);
	QTableWidget *table = labels_table(widget);
	QVERIFY(table);
	QCOMPARE(table->rowCount(), 2);
	QCOMPARE(module_of(table, 0)->value(), 0);
	QCOMPARE(table->item(0, 1)->text(), QStringLiteral("PS 307"));
	QCOMPARE(module_of(table, 1)->value(), 2);
	QCOMPARE(table->item(1, 1)->text(), QStringLiteral("SM 321"));

	QVERIFY(QMetaObject::invokeMethod(&widget, "on_m_buttonBox_accepted"));
	QCOMPARE(widget.editedData().plcMasterData().moduleLabels,
			 data.m_plc_master_data.moduleLabels);
}

/**
	Pressing - takes the selected label away, no other.
*/
void tst_plcmodulelabels::theRemoveButtonTakesTheSelectedLabelAway()
{
	ElementData data = plc_data();
	data.m_plc_master_data.moduleLabels.insert(0, QStringLiteral("PS 307"));
	data.m_plc_master_data.moduleLabels.insert(2, QStringLiteral("SM 321"));

	ElementPropertiesEditorWidget widget(data);
	QTableWidget *table = labels_table(widget);
	QPushButton *remove = labels_button(table, QStringLiteral("-"));
	QVERIFY(table && remove);

	table->selectRow(1);
	remove->click();
	QCOMPARE(table->rowCount(), 1);
	QCOMPARE(table->item(0, 1)->text(), QStringLiteral("PS 307"));
}

QET_APP_TEST_MAIN(tst_plcmodulelabels)
#include "tst_plcmodulelabels.moc"
