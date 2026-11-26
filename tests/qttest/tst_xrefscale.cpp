// SPDX-License-Identifier: GPL-2.0-or-later
#include <QtTest>

#include "properties/xrefproperties.h"

/**
	The scale factor of a cross reference reads back from a project's
	<xref xrefscalefactor="..."> and from the settings file. A project
	written before the attribute existed has no such attribute: read
	as-is it would draw every cross reference at the size it has always
	been drawn with, so a missing, empty or garbage value has to fall
	back to 1.0, and a valid one has to be kept.
*/
class tst_xrefscale : public QObject
{
	Q_OBJECT
	QTemporaryDir m_dir;

	static qreal fromXml(const QString &attribute, bool present = true)
	{
		QDomDocument doc;
		QDomElement e = doc.createElement(QStringLiteral("xref"));
		e.setAttribute(QStringLiteral("type"),
					   QStringLiteral("protection"));
		if (present)
			e.setAttribute(QStringLiteral("xrefscalefactor"),
						   attribute);
		XRefProperties xrp;
		xrp.fromXml(e);
		return xrp.xrefScaleFactor();
	}

	qreal fromSettings(const QVariant &value, bool present = true)
	{
		const QString path = m_dir.filePath(QStringLiteral("s.ini"));
		QSettings settings(path, QSettings::IniFormat);
		settings.clear();
		if (present)
			settings.setValue(QStringLiteral("tst/xrefscalefactor"),
							  value);
		XRefProperties xrp;
		xrp.fromSettings(settings, QStringLiteral("tst/"));
		return xrp.xrefScaleFactor();
	}

private slots:
	void initTestCase()
	{
		QVERIFY(m_dir.isValid());
	}

	void defaultsToUnchangedSize()
	{
		XRefProperties xrp;
		QCOMPARE(xrp.xrefScaleFactor(), 1.0);
	}

	void xml_data()
	{
		QTest::addColumn<QString>("stored");
		QTest::addColumn<double>("expected");
		QTest::newRow("bigger")   << QStringLiteral("1.5") << 1.5;
		QTest::newRow("smaller")  << QStringLiteral("0.5") << 0.5;
		QTest::newRow("maximum")  << QStringLiteral("3.0") << 3.0;
		QTest::newRow("one")      << QStringLiteral("1.0") << 1.0;
		QTest::newRow("garbage")  << QStringLiteral("Sideways") << 1.0;
		QTest::newRow("negative") << QStringLiteral("-2.0") << 1.0;
		QTest::newRow("zero")     << QStringLiteral("0") << 1.0;
		QTest::newRow("empty")    << QString() << 1.0;
	}

	void xml()
	{
		QFETCH(QString, stored);
		QFETCH(double, expected);
		QCOMPARE(fromXml(stored), expected);
	}

	/**
		A project saved before this attribute existed opens with the
		cross references exactly as big as they have always been.
	*/
	void xmlMissing()
	{
		QCOMPARE(fromXml(QString(), false), 1.0);
	}

	/**
		A file which never asked for another size is written back the
		way it was written before the attribute existed: 1.0 is not
		written at all, so saving an untouched project changes nothing.
	*/
	void xmlRoundTrip()
	{
		QDomDocument doc;
		XRefProperties xrp;
		xrp.setXrefScaleFactor(1.0);
		const QDomElement one = xrp.toXml(doc);
		QCOMPARE(one.attribute(QStringLiteral("xrefscalefactor")),
				 QString());

		xrp.setXrefScaleFactor(2.5);
		const QDomElement written = xrp.toXml(doc);
		QCOMPARE(written.attribute(QStringLiteral("xrefscalefactor")),
				 QStringLiteral("2.5"));

		XRefProperties read;
		read.fromXml(written);
		QCOMPARE(read.xrefScaleFactor(), 2.5);
	}

	void settings_data()
	{
		QTest::addColumn<QVariant>("stored");
		QTest::addColumn<double>("expected");
		QTest::newRow("bigger")   << QVariant(1.7) << 1.7;
		QTest::newRow("smaller")  << QVariant(0.5) << 0.5;
		QTest::newRow("one")      << QVariant(1.0) << 1.0;
		QTest::newRow("garbage")
				<< QVariant(QStringLiteral("Sideways")) << 1.0;
		QTest::newRow("negative") << QVariant(-1.0) << 1.0;
		QTest::newRow("zero")     << QVariant(0.0) << 1.0;
	}

	void settings()
	{
		QFETCH(QVariant, stored);
		QFETCH(double, expected);
		QCOMPARE(fromSettings(stored), expected);
	}

	void settingsMissing()
	{
		QCOMPARE(fromSettings(QVariant(), false), 1.0);
	}

	/**
		The project configuration page saves only when the properties
		changed, comparing them with operator==: a factor which differs
		has to be seen as a change, and one which reads back as the same
		number must not be one.
	*/
	void equality()
	{
		XRefProperties a, b;
		QVERIFY(a == b);

		b.setXrefScaleFactor(1.5);
		QVERIFY(a != b);

		a.setXrefScaleFactor(1.5);
		QVERIFY(a == b);
	}
};

QTEST_GUILESS_MAIN(tst_xrefscale)
#include "tst_xrefscale.moc"
