#include "scenario_driver.h"

#include "metrics.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontInfo>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QTimer>
#include <QUdpSocket>
#include <QtTest/QTest>

#include <QElapsedTimer>

#include <cmath>
#include <memory>
#include <cstdio>
#include <functional>

namespace
{
// Items made by a Repeater have no QObject parent: search the visual tree instead (the pop-ups' overlay included).
QQuickItem *findItem(QQuickItem *root, const QString &name)
{
	if (root->objectName() == name && root->isVisible()) { return root; }

	for (QQuickItem *child : root->childItems()) {
		if (QQuickItem *found = findItem(child, name)) { return found; }
	}

	return nullptr;
}
}

ScenarioDriver::ScenarioDriver(QQmlEngine *engine, QQuickWindow *window, Metrics *metrics, const QString &outputDir, QObject *parent)
	: QObject(parent), _engine(engine), _window(window), _metrics(metrics), _outputDir(outputDir)
{
}

bool ScenarioDriver::load(const QString &file)
{
	QFile f(file);

	if (!f.open(QIODevice::ReadOnly)) { return false; }

	QJsonParseError error;
	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &error);

	if (!doc.isObject()) {
		fprintf(stderr, "senaryo okunamadı: %s\n", qPrintable(error.errorString()));
		return false;
	}

	_steps = doc.object().value("steps").toArray();
	_scenarioDir = QFileInfo(file).absolutePath();
	_engine->rootContext()->setContextProperty("scenarioDir", _scenarioDir); // a scenario's own files (samples)
	return true;
}

QString ScenarioDriver::path(const QString &name) const
{
	return QFileInfo(name).isAbsolute() ? name : QDir(_outputDir).filePath(name);
}

namespace
{
// QML's own warnings (binding loops, errors in expressions) fail a scenario: they are bugs, even when the screen looks
// right. Counted here, reported at the end.
int qmlWarnings = 0;
QtMessageHandler previousHandler = nullptr;

void countQmlWarnings(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
	if (type == QtWarningMsg && (msg.contains("Binding loop") || msg.contains("TypeError") || msg.contains("ReferenceError")
				     || msg.contains("Unable to assign") || msg.contains("is not a type")
				     || msg.contains("restoreMode has not been set"))) {
		qmlWarnings++;
	}

	if (previousHandler) { previousHandler(type, context, msg); }
}
}

void ScenarioDriver::watchQmlWarnings()
{
	previousHandler = qInstallMessageHandler(countQmlWarnings);
}

QVariant ScenarioDriver::readPath(const QString &path) const
{
	QVariant v;
	const QStringList parts = path.split('.');

	for (int i = 0; i < parts.size(); i++) {
		QString part = parts[i], pick;
		const int open = part.indexOf('[');

		if (open > 0 && part.endsWith(']')) {
			pick = part.mid(open + 1, part.size() - open - 2);
			part = part.left(open);
		}

		if (i == 0) {
			v = part == "root" ? QVariant::fromValue<QObject *>(_window) : _engine->rootContext()->contextProperty(part);
		} else if (v.type() == QVariant::Map) {
			v = v.toMap().value(part);
		} else if (QObject *o = v.value<QObject *>()) {
			v = o->property(part.toUtf8().constData());
		} else {
			return QVariant();
		}

		if (v.userType() == qMetaTypeId<QJSValue>()) { v = v.value<QJSValue>().toVariant(); }

		if (!pick.isEmpty()) { // [key=value]: the first item of the list whose key has that value
			const QString key = pick.section('=', 0, 0), wanted = pick.section('=', 1);
			QVariant found;

			for (const QVariant &item : v.toList()) {
				if (item.toMap().value(key).toString() == wanted) { found = item; break; }
			}

			v = found;
		}
	}

	return v;
}

QString ScenarioDriver::sampleText(const QVariant &value, int decimals)
{
	if (!value.isValid() || value.isNull()) { return QStringLiteral("-"); }

	switch (value.userType()) {
	case QMetaType::Bool:
		return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");

	case QMetaType::Double:
	case QMetaType::Float: {
		const double x = value.toDouble();

		if (decimals >= 0) { return QString::number(x, 'f', decimals); }

		return x == std::floor(x) && std::abs(x) < 1e15 ? QString::number(qint64(x)) : QString::number(x, 'g', 8);
	}

	default:
		return value.toString();
	}
}

void ScenarioDriver::begin()
{
	QTimer::singleShot(0, this, &ScenarioDriver::step);
}

void ScenarioDriver::fail(const QString &why)
{
	_failures++;
	printf("BAŞARISIZ (adım %d): %s\n", _index, qPrintable(why));
	fflush(stdout);
}

QStringList ScenarioDriver::overflowing(QQuickWindow *window)
{
	QStringList found;
	const QRectF bounds(-0.5, -0.5, window->width() + 1.0, window->height() + 1.0);
	std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
		if (!item->isVisible() || item->opacity() <= 0) { return; }

		const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));

		if (item->width() > 0 && item->height() > 0 && !bounds.contains(r)) {
			found << QStringLiteral("%1 (%2) %3,%4 %5×%6").arg(item->objectName(), QString(item->metaObject()->className()))
			      .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
		}

		if (item->clip()) { return; } // what is under a clipping item cannot leave it

		for (QQuickItem *child : item->childItems()) { walk(child); }
	};

	for (QQuickItem *child : window->contentItem()->childItems()) { walk(child); }

	return found;
}

QStringList ScenarioDriver::cutItems(QQuickWindow *window)
{
	QStringList found;

	// one layer (the window's content, then each pop-up) at a time: a pop-up lies over the content on purpose
	for (QQuickItem *layer : window->contentItem()->childItems()) {
		QList<QPair<QQuickItem *, QRectF>> buttons;
		// visible: the part of the scene the ancestors leave; a Flickable does not cut the way it scrolls
		std::function<void(QQuickItem *, QRectF, bool)> walk = [&](QQuickItem *item, QRectF visible, bool inButton) {
			if (!item->isVisible() || item->opacity() <= 0) { return; }

			const bool button = item->inherits("QQuickAbstractButton"), field = item->inherits("QQuickTextInput"),
				   text = item->inherits("QQuickText");
			QRectF own(0, 0, item->width(), item->height());
			QString words = item->property("text").toString().simplified().left(40);

			// a text is painted at its own content size, which can be larger than the item
			if (text && !words.isEmpty()) {
				own.setWidth(std::max(item->width(), item->property("contentWidth").toReal()));
				own.setHeight(item->property("contentHeight").toReal());
			}

			const QRectF r = item->mapRectToScene(own);

			if ((button || field || (text && !words.isEmpty())) && !r.isEmpty()
			    && !visible.adjusted(-1.5, -1.5, 1.5, 1.5).contains(r)) {
				found << QStringLiteral("kesik: \"%1\" %2 (%3,%4 %5×%6)").arg(words, item->objectName()).arg(r.x()).arg(r.y())
				      .arg(r.width()).arg(r.height());
				return;
			}

			if (text && inButton && words.size() > 1 && item->property("truncated").toBool()) {
				found << QStringLiteral("düğme yazısı kısaldı: \"%1\"").arg(words);
			}

			if (button) { buttons << qMakePair(item, r); }

			if (item->clip()) {
				const QRectF part = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
				const bool scrolls = item->inherits("QQuickFlickable");
				const bool across = scrolls && item->property("contentWidth").toReal() > item->width() + 0.5;
				const bool down = scrolls && item->property("contentHeight").toReal() > item->height() + 0.5;
				const qreal far = 1e6; // what scrolls into view is not cut
				const QRectF kept = visible.intersected(part);
				visible = QRectF(QPointF(across ? -far : kept.left(), down ? -far : kept.top()),
						 QPointF(across ? far : kept.right(), down ? far : kept.bottom()));
			}

			for (QQuickItem *child : item->childItems()) { walk(child, visible, inButton || button); }
		};
		walk(layer, QRectF(0, 0, window->width(), window->height()), false);

		for (int i = 0; i < buttons.size(); i++) {
			for (int j = i + 1; j < buttons.size(); j++) {
				const QRectF over = buttons[i].second.intersected(buttons[j].second);

				if (over.width() > 1.5 && over.height() > 1.5 && !buttons[i].first->isAncestorOf(buttons[j].first)) {
					found << QStringLiteral("üst üste: \"%1\" ile \"%2\"").arg(buttons[i].first->property("text").toString(),
						 buttons[j].first->property("text").toString());
				}
			}
		}
	}

	return found;
}

namespace
{
void eachText(QQuickItem *item, const std::function<void(QQuickItem *)> &visit)
{
	if (!item->isVisible() || item->opacity() <= 0) { return; }

	if (item->inherits("QQuickText") && !item->property("text").toString().isEmpty()) { visit(item); }

	for (QQuickItem *child : item->childItems()) { eachText(child, visit); }
}
}

QStringList ScenarioDriver::smallTexts(QQuickWindow *window, int pixels)
{
	QStringList found;
	eachText(window->contentItem(), [&](QQuickItem *item) {
		const int size = QFontInfo(item->property("font").value<QFont>()).pixelSize();

		if (size < pixels) { found << QStringLiteral("%1 \"%2\"").arg(size).arg(item->property("text").toString().left(40)); }
	});
	return found;
}

QStringList ScenarioDriver::elidedTexts(QQuickWindow *window)
{
	QStringList found;
	eachText(window->contentItem(), [&](QQuickItem *item) {
		// a one-letter button ("+") counts as elided to Qt, though it is drawn whole
		if (item->property("truncated").toBool() && item->property("text").toString().size() > 1) { found << item->property("text").toString().left(40); }
	});
	return found;
}

void ScenarioDriver::step()
{
	if (_index >= _steps.size()) {
		if (qmlWarnings > 0) { fail(QStringLiteral("%1 QML uyarısı (yukarıda)").arg(qmlWarnings)); }

		printf(_failures == 0 ? "senaryo bitti: bütün denetimler geçti\n" : "senaryo bitti: %d denetim BAŞARISIZ\n", _failures);
		fflush(stdout);
		QCoreApplication::exit(_failures == 0 ? 0 : 1);
		return;
	}

	const QJsonObject a = _steps[_index++].toObject();
	int delay = 30; // a little time between steps, so that the window has drawn what the step changed

	if (a.contains("wait")) {
		delay = a.value("wait").toInt();
	} else if (a.contains("qml")) {
		QQmlExpression expr(qmlContext(_window), _window, a.value("qml").toString());
		const QVariant result = expr.evaluate();

		if (expr.hasError()) { fail("qml hatası: " + expr.error().toString()); }
		else if (a.value("show").toBool()) { printf("qml: %s\n", qPrintable(result.toString())); }
	} else if (a.contains("expect")) {
		// a QML expression that must be true; "why" says what it checks (printed either way)
		QQmlExpression expr(qmlContext(_window), _window, a.value("expect").toString());
		const QVariant result = expr.evaluate();
		const QString why = a.value("why").toString(a.value("expect").toString());

		if (expr.hasError()) { fail(why + " — qml hatası: " + expr.error().toString()); }
		else if (!result.toBool()) { fail(why); }
		else { printf("geçti: %s\n", qPrintable(why)); }
	} else if (a.contains("no_overflow")) {
		const QStringList found = overflowing(_window);

		if (found.isEmpty()) {
			printf("geçti: %d × %d pencerede taşan öğe yok\n", _window->width(), _window->height());
		} else {
			fail(QStringLiteral("%1 öğe pencereden taşıyor: %2").arg(found.size()).arg(found.mid(0, 8).join("; ")));
		}
	} else if (a.contains("no_cut")) {
		const QStringList found = cutItems(_window);

		if (found.isEmpty()) {
			printf("geçti: %d × %d pencerede kesik ya da üst üste binen öğe yok\n", _window->width(), _window->height());
		} else {
			fail(QStringLiteral("%1 öğe okunamıyor ya da erişilemiyor: %2").arg(found.size()).arg(found.mid(0, 12).join("; ")));
		}
	} else if (a.contains("smallest_text")) {
		const int least = a.value("smallest_text").toInt();
		const QStringList found = smallTexts(_window, least);

		if (found.isEmpty()) { printf("geçti: %d pikselden küçük yazı yok\n", least); }
		else { fail(QStringLiteral("%1 yazı %2 pikselden küçük: %3").arg(found.size()).arg(least).arg(found.mid(0, 8).join("; "))); }
	} else if (a.contains("elided_at_most")) {
		const QStringList found = elidedTexts(_window);
		const int most = a.value("elided_at_most").toInt();

		if (found.size() > most) { fail(QStringLiteral("%1 yazı \"…\" ile kısalıyor (en çok %2): %3").arg(found.size()).arg(most).arg(found.join("; "))); }
		else { printf("geçti: \"…\" ile kısalan yazı %d (en çok %d): %s\n", found.size(), most, qPrintable(found.join("; "))); }
	} else if (a.contains("mouse")) {
		const QJsonArray n = a.value("mouse").toArray();
		QTest::mouseMove(_window, QPoint(n[0].toInt(), n[1].toInt()));
	} else if (a.contains("click")) {
		const QJsonArray n = a.value("click").toArray();
		QTest::mouseClick(_window, Qt::LeftButton, Qt::NoModifier, QPoint(n[0].toInt(), n[1].toInt()));
	} else if (a.contains("hover_item") || a.contains("click_item")) {
		// an item found by its objectName: hover over or click its middle
		const bool click = a.contains("click_item");
		const QString name = a.value(click ? "click_item" : "hover_item").toString();
		QQuickItem *item = findItem(_window->contentItem(), name);

		if (!item || !item->isVisible()) {
			fail(QStringLiteral("'%1' adında görünür öğe yok").arg(name));
		} else {
			// "at": [dx, dy] from the middle (e.g. the gap below an item)
			const QJsonArray at = a.value("at").toArray();
			const QPoint place = item->mapToScene(QPointF(item->width() / 2 + at.at(0).toDouble(),
			                                              item->height() / 2 + at.at(1).toDouble())).toPoint();

			if (click) { QTest::mouseClick(_window, Qt::LeftButton, Qt::NoModifier, place); }
			else { QTest::mouseMove(_window, place); }
		}
	} else if (a.contains("hold_item")) {
		// press an item's middle, move "at" [dx, dy] from it and keep it pressed; "let_go" ends it (the on-screen sticks)
		QQuickItem *item = findItem(_window->contentItem(), a.value("hold_item").toString());

		if (!item || !item->isVisible()) {
			fail(QStringLiteral("'%1' adında görünür öğe yok").arg(a.value("hold_item").toString()));
		} else {
			const QJsonArray at = a.value("at").toArray();
			const QPointF middle(item->width() / 2, item->height() / 2);
			_held = item->mapToScene(middle + QPointF(at.at(0).toDouble(), at.at(1).toDouble())).toPoint();
			QTest::mousePress(_window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(middle).toPoint());
			QTest::mouseMove(_window, _held);
		}
	} else if (a.contains("let_go")) {
		QTest::mouseRelease(_window, Qt::LeftButton, Qt::NoModifier, _held);
	} else if (a.contains("slide_item")) {
		// press an item (a slider, the route's bar), move to a share of its width in ten steps, let go: from, to 0…1
		const QString name = a.value("slide_item").toString();
		QQuickItem *item = findItem(_window->contentItem(), name);

		if (!item) {
			fail(QStringLiteral("'%1' adında görünür öğe yok").arg(name));
		} else {
			const double from = a.value("from").toDouble(0.5), to = a.value("to").toDouble();
			const auto place = [item](double share) {
				return item->mapToScene(QPointF(1 + share * (item->width() - 2), item->height() / 2)).toPoint();
			};
			QTest::mousePress(_window, Qt::LeftButton, Qt::NoModifier, place(from));

			for (int i = 1; i <= 10; i++) { QTest::mouseMove(_window, place(from + (to - from) * i / 10), 15); }

			QTest::mouseRelease(_window, Qt::LeftButton, Qt::NoModifier, place(to));
		}
	} else if (a.contains("rect_of")) {
		// the window rectangle of an item found by its objectName (of several: the rectangle around them all) against a
		// QML rect, within 1 px: the introduction tour's highlight is where the item is on the screen
		const QJsonValue names = a.value("rect_of");
		const QStringList list = names.isArray() ? names.toVariant().toStringList() : QStringList{names.toString()};
		QRectF wanted;
		QString missing;

		for (const QString &name : list) {
			QQuickItem *item = findItem(_window->contentItem(), name);

			if (!item) { missing = name; break; }

			const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
			wanted = wanted.isNull() ? r : wanted.united(r);
		}

		wanted = wanted.intersected(QRectF(0, 0, _window->width(), _window->height()));
		QQmlExpression expr(qmlContext(_window), _window, a.value("is").toString());
		const QRectF got = expr.evaluate().toRectF();
		const QString why = a.value("why").toString(list.join(" + "));
		const auto far = [](const QRectF &x, const QRectF &y) {
			return std::abs(x.left() - y.left()) > 1 || std::abs(x.top() - y.top()) > 1 || std::abs(x.right() - y.right()) > 1
			       || std::abs(x.bottom() - y.bottom()) > 1;
		};

		if (!missing.isEmpty()) {
			fail(QStringLiteral("%1 — '%2' adında görünür öğe yok").arg(why, missing));
		} else if (expr.hasError()) {
			fail(why + " — qml hatası: " + expr.error().toString());
		} else if (far(wanted, got)) {
			fail(QStringLiteral("%1 — öğe %2,%3 %4×%5, bulunan %6,%7 %8×%9").arg(why).arg(wanted.x()).arg(wanted.y())
			     .arg(wanted.width()).arg(wanted.height()).arg(got.x()).arg(got.y()).arg(got.width()).arg(got.height()));
		} else {
			printf("geçti: %s\n", qPrintable(why));
		}
	} else if (a.contains("absent_item")) {
		// no visible item of this objectName (hidden in real flight, not only greyed)
		const QString name = a.value("absent_item").toString();

		if (findItem(_window->contentItem(), name)) { fail(QStringLiteral("'%1' görünmemeliydi ama görünüyor").arg(name)); }
		else { printf("geçti: '%s' görünmüyor\n", qPrintable(name)); }
	} else if (a.contains("wait_until")) {
		// wait until a QML expression is true (checked every 100 ms), at most at_most ms
		const QString condition = a.value("wait_until").toString();
		const int atMost = a.value("at_most").toInt(20000);
		const bool must = a.value("must").toBool(false);
		auto *counter = new QElapsedTimer();
		counter->start();
		auto *stepTimer = new QTimer(this);
		connect(stepTimer, &QTimer::timeout, this, [this, stepTimer, counter, condition, atMost, must] {
			QQmlExpression expr(qmlContext(_window), _window, condition);
			const bool ok = expr.evaluate().toBool();

			if (ok || counter->elapsed() > atMost) {
				printf("koşul '%s': %s (%lld ms)\n", qPrintable(condition), ok ? "sağlandı" : "SAĞLANMADI", counter->elapsed());
				fflush(stdout);

				if (!ok && must) { fail("koşul sağlanmadı: " + condition); }

				stepTimer->stop();
				stepTimer->deleteLater();
				delete counter;
				QTimer::singleShot(30, this, &ScenarioDriver::step);
			}
		});
		stepTimer->start(100);
		return;
	} else if (a.contains("drag_item")) {
		// drag the border at the left of an item back and forth (dx px, for duration ms), as a hand would: one move
		// every 8 ms; the next step starts when the drag ends
		QQuickItem *item = findItem(_window->contentItem(), a.value("drag_item").toString());

		if (!item) {
			fail(QStringLiteral("'%1' yok").arg(a.value("drag_item").toString()));
		} else {
			const QPoint start = item->mapToScene(QPointF(-4, item->height() / 2)).toPoint();
			const int dx = a.value("dx").toInt(200), duration = a.value("duration").toInt(4000);
			QTest::mousePress(_window, Qt::LeftButton, Qt::NoModifier, start);
			auto *stepTimer = new QTimer(this);
			auto *counter = new QElapsedTimer();
			counter->start();
			auto last = std::make_shared<QPoint>(start);
			connect(stepTimer, &QTimer::timeout, this, [this, stepTimer, counter, start, dx, duration, last] {
				const qint64 t = counter->elapsed();

				if (t >= duration) {
					stepTimer->stop();
					stepTimer->deleteLater();
					QTest::mouseRelease(_window, Qt::LeftButton, Qt::NoModifier, *last); // let go where the hand is
					delete counter;
					QTimer::singleShot(30, this, &ScenarioDriver::step);
					return;
				}

				const int x = start.x() - int(dx * 0.5 * (1 - std::cos(2 * M_PI * t / 2000.0)));
				*last = QPoint(x, start.y());
				QTest::mouseMove(_window, *last);
			});
			stepTimer->start(8);
			return;
		}
	} else if (a.contains("key")) {
		const QKeySequence seq(a.value("key").toString());

		if (!seq.isEmpty()) {
			const int k = seq[0];
			QTest::keyClick(_window, Qt::Key(k & ~Qt::KeyboardModifierMask), Qt::KeyboardModifiers(k & Qt::KeyboardModifierMask));
		}
	} else if (a.contains("key_press") || a.contains("key_release")) {
		// a key held down (the keyboard panel): press now, release in a later step
		const bool press = a.contains("key_press");
		const QKeySequence seq(a.value(press ? "key_press" : "key_release").toString());

		if (!seq.isEmpty()) {
			const int k = seq[0];
			const auto key = Qt::Key(k & ~Qt::KeyboardModifierMask);
			const auto mods = Qt::KeyboardModifiers(k & Qt::KeyboardModifierMask);

			if (press) { QTest::keyPress(_window, key, mods); }
			else { QTest::keyRelease(_window, key, mods); }
		}
	} else if (a.contains("type")) {
		for (const QChar c : a.value("type").toString()) { QTest::keyClick(_window, c.toLatin1()); } // ASCII only
	} else if (a.contains("shot")) {
		const QString file = path(a.value("shot").toString());
		QDir().mkpath(QFileInfo(file).path());
		const bool ok = _window->grabWindow().save(file, nullptr, a.value("quality").toInt(-1));
		printf("resim %s: %s\n", ok ? "kaydedildi" : "KAYDEDİLEMEDİ", qPrintable(file));
	} else if (a.contains("measure_start")) {
		_metrics->drawContinuously(a.value("continuous").toBool(true));
		_metrics->begin(a.value("measure_start").toString());
	} else if (a.contains("measure_end")) {
		_metrics->finish();
		_metrics->drawContinuously(false);
	} else if (a.contains("note")) {
		_extra[a.value("key_name").toString("note")] = a.value("note").toVariant();
	} else if (a.contains("measure_save")) {
		const QString file = path(a.value("measure_save").toString());
		QDir().mkpath(QFileInfo(file).path());
		printf("ölçüm %s: %s\n", _metrics->save(file, _extra) ? "kaydedildi" : "KAYDEDİLEMEDİ", qPrintable(file));
	} else if (a.contains("send_udp")) {
		// the bytes of a file as one datagram to 127.0.0.1:<port> (made-up MAVLink or Vision status for a test)
		QFile f(QDir(_scenarioDir).filePath(a.value("send_udp").toString()));
		QQmlExpression expr(qmlContext(_window), _window, a.value("port_expr").toString());
		const int port = expr.evaluate().toInt();

		if (!f.open(QIODevice::ReadOnly) || port <= 0) {
			fail(QStringLiteral("send_udp: %1 açılamadı ya da port yok").arg(f.fileName()));
		} else {
			QByteArray bytes = f.readAll();
			// "replace": {"@KAYIT@": "<QML expression>"}: a status that names a folder of the test's samples
			const QJsonObject replace = a.value("replace").toObject();

			for (auto it = replace.constBegin(); it != replace.constEnd(); ++it) {
				QQmlExpression value(qmlContext(_window), _window, it.value().toString());
				bytes.replace(it.key().toUtf8(), value.evaluate().toString().toUtf8());
			}

			QUdpSocket socket;
			socket.writeDatagram(bytes, QHostAddress::LocalHost, quint16(port));
			const int every = a.value("every_ms").toInt();

			if (every > 0) { // on and on, as the real sender (a scenario under load must not outlast its 1 s rule)
				const QString name = a.value("send_udp").toString();
				delete _senders.take(name);
				auto *timer = new QTimer(this);
				connect(timer, &QTimer::timeout, this, [bytes, port] {
					QUdpSocket again;
					again.writeDatagram(bytes, QHostAddress::LocalHost, quint16(port));
				});
				timer->start(every);
				_senders.insert(name, timer);
			}
		}
	} else if (a.contains("stop_udp")) {
		delete _senders.take(a.value("stop_udp").toString());
	} else if (a.contains("sim_status")) {
		// recorded SİM status messages (one JSON line each, m06 Adım 51) given to the interface as Gazebo would
		QFile f(QDir(_scenarioDir).filePath(a.value("sim_status").toString()));
		QObject *target = _engine->rootContext()->contextProperty("simBlocks").value<QObject *>();

		if (!f.open(QIODevice::ReadOnly | QIODevice::Text) || !target) {
			fail(QStringLiteral("sim_status: %1 açılamadı ya da simBlocks yok").arg(f.fileName()));
		} else {
			for (const QByteArray &line : f.readAll().split('\n')) {
				if (!line.trimmed().isEmpty()) { QMetaObject::invokeMethod(target, "takeText", Q_ARG(QString, QString::fromUtf8(line))); }
			}
		}
	} else if (a.contains("sample")) {
		QStringList words{a.value("sample").toString()};

		for (const QJsonValue &v : a.value("values").toArray()) {
			const QJsonArray d = v.toArray();
			words << d[0].toString() + '=' + sampleText(readPath(d[1].toString()), d.size() > 2 ? d[2].toInt() : -1);
		}

		printf("%s\n", qPrintable(words.join(' ')));
	} else if (a.contains("print")) {
		printf("%s\n", qPrintable(a.value("print").toString()));
	} else if (a.contains("quit")) {
		if (qmlWarnings > 0) { fail(QStringLiteral("%1 QML uyarısı (yukarıda)").arg(qmlWarnings)); }

		printf(_failures == 0 ? "senaryo bitti: bütün denetimler geçti\n" : "senaryo bitti: %d denetim BAŞARISIZ\n", _failures);
		fflush(stdout);
		QCoreApplication::exit(_failures > 0 ? 1 : a.value("quit").toInt());
		return;
	} else {
		fail("bilinmeyen adım: " + QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact)));
	}

	fflush(stdout);
	QTimer::singleShot(delay, this, &ScenarioDriver::step);
}
