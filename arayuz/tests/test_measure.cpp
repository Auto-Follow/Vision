// Task group 10 (spec 14a): the speed measurement names what made a tick late, and a scenario's "sample" step reads
// values without QML. Runs inside the interface's own TimedApplication (metrics.h), as the program does.
#include "metrics.h"
#include "scenario_driver.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

namespace
{
void busy(int ms)
{
	QElapsedTimer t;
	t.start();

	while (t.elapsed() < ms) {}
}

QJsonObject part(const QString &file, const QString &name)
{
	QFile f(file);
	f.open(QIODevice::ReadOnly);
	return QJsonDocument::fromJson(f.readAll()).object().value("bolumler").toObject().value(name).toObject();
}
}

class TestMeasure : public QObject
{
	Q_OBJECT

private slots:
	void lateTickNamesTheEvent();
	void selfDeletingReceiverIsSafe();
	void sampleReadsWithoutQml();
	void sampleText();
};

// a timer whose slot works 30 ms: the late tick after it names that timer, the events' sum covers the lateness
void TestMeasure::lateTickNamesTheEvent()
{
	QQuickWindow window;
	Metrics metrics;
	metrics.attach(&window);
	static_cast<TimedApplication *>(qApp)->metrics = &metrics;
	QTimer slow;
	slow.setObjectName("busy_timer");
	slow.setSingleShot(true);
	connect(&slow, &QTimer::timeout, [] { busy(30); });
	metrics.begin("deneme");
	QTest::qWait(100);
	slow.start(20);
	QTest::qWait(300);
	metrics.finish();
	static_cast<TimedApplication *>(qApp)->metrics = nullptr;
	QTemporaryDir dir;
	QVERIFY(metrics.save(dir.filePath("olcum.json")));
	QFile file(dir.filePath("olcum.json"));
	QVERIFY(file.open(QIODevice::ReadOnly));
	const QJsonObject whole = QJsonDocument::fromJson(file.readAll()).object();
	QVERIFY(whole.value("islemci").toString().size() > 3); // which processor, never the computer's name
	QVERIFY(!whole.contains("makine"));
	const QJsonObject o = part(dir.filePath("olcum.json"), "deneme");
	QVERIFY(o.value("gec_kalan_adim_sayisi").toInt() >= 1);
	const QJsonObject worst = o.value("gec_kalan_adimlar").toArray().first().toObject();
	QVERIFY2(worst.value("gecikme_ms").toDouble() >= 25, qPrintable(QString::number(worst.value("gecikme_ms").toDouble())));
	QVERIFY2(worst.value("en_uzun").toString().startsWith("QTimer busy_timer (20 ms) · Timer"), qPrintable(worst.value("en_uzun").toString()));
	QVERIFY(worst.value("en_uzun_ms").toDouble() >= 29);
	QVERIFY(worst.value("olaylar_ms").toDouble() >= worst.value("en_uzun_ms").toDouble());
	const QJsonObject slowest = o.value("uzun_isler_4ms").toArray().first().toObject();
	QCOMPARE(slowest.value("is").toString(), worst.value("en_uzun").toString());
	QCOMPARE(slowest.value("sayi").toInt(), 1);
}

// QTimer::singleShot's own timer deletes itself in its event: named without touching it
void TestMeasure::selfDeletingReceiverIsSafe()
{
	QQuickWindow window;
	Metrics metrics;
	metrics.attach(&window);
	static_cast<TimedApplication *>(qApp)->metrics = &metrics;
	metrics.begin("silinen");
	QTimer::singleShot(10, [] { busy(12); });
	QTest::qWait(200);
	metrics.finish();
	static_cast<TimedApplication *>(qApp)->metrics = nullptr;
	QTemporaryDir dir;
	QVERIFY(metrics.save(dir.filePath("olcum.json")));
	const QJsonArray slow = part(dir.filePath("olcum.json"), "silinen").value("uzun_isler_4ms").toArray();
	QVERIFY(!slow.isEmpty());
	QVERIFY2(slow.first().toObject().value("is").toString().startsWith("(kendini silen nesne)"),
		 qPrintable(slow.first().toObject().value("is").toString()));
}

// properties of a QObject, keys of nested maps, a list's item by a key; nothing missing makes up a value
void TestMeasure::sampleReadsWithoutQml()
{
	QQmlEngine engine;
	QQuickWindow window;
	Metrics metrics;
	QObject source;
	source.setProperty("health", QVariantMap{{"t", 12.3456}, {"link", QVariantMap{{"quality", 87}, {"lost", 1.5}}}});
	engine.rootContext()->setContextProperty("mavlink", &source);
	engine.rootContext()->setContextProperty("items", QVariantList{QVariantMap{{"name", "PX4"}, {"level", 0}},
								       QVariantMap{{"name", "Bağlantı"}, {"level", 3}}});
	window.setObjectName("pencere");
	ScenarioDriver driver(&engine, &window, &metrics, QDir::tempPath());
	QCOMPARE(driver.readPath("mavlink.health.link.quality").toInt(), 87);
	QCOMPARE(driver.readPath("mavlink.health.t").toDouble(), 12.3456);
	QCOMPARE(driver.readPath("items[name=Bağlantı].level").toInt(), 3);
	QCOMPARE(driver.readPath("root.objectName").toString(), QString("pencere"));
	QVERIFY(!driver.readPath("mavlink.health.vibration.accel").isValid());
	QVERIFY(!driver.readPath("items[name=Yok].level").isValid());
	QVERIFY(!driver.readPath("nothing.at.all").isValid());
}

void TestMeasure::sampleText()
{
	QCOMPARE(ScenarioDriver::sampleText(QVariant(12.3456), 3), QString("12.346"));
	QCOMPARE(ScenarioDriver::sampleText(QVariant(100.0), -1), QString("100"));
	QCOMPARE(ScenarioDriver::sampleText(QVariant(87), -1), QString("87"));
	QCOMPARE(ScenarioDriver::sampleText(QVariant(true), -1), QString("true"));
	QCOMPARE(ScenarioDriver::sampleText(QVariant(), 2), QString("-"));
	QCOMPARE(ScenarioDriver::sampleText(QVariant(QString("good")), -1), QString("good"));
}

int main(int argc, char **argv)
{
	TimedApplication app(argc, argv);
	TestMeasure test;
	return QTest::qExec(&test, argc, argv);
}

#include "test_measure.moc"
