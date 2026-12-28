// Runs a test scenario (a JSON file) inside the interface, step by step, without anybody at the screen: wait, change
// something through QML, move the mouse, click, press a key, check a condition, save a picture of the window, measure.
// Mouse and keys go through Qt's own input path (QTest), so hovering, clicking and shortcuts behave as with a real
// mouse and keyboard. The program exits with 0 when every step passed, 1 when an "expect" failed or an item was missing.
//   {"steps": [{"wait": 1500}, {"qml": "root.mode = 'real'"}, {"mouse": [800, 30]}, {"click": [40, 300]},
//              {"hover_item": "status"}, {"click_item": "side_blocks"}, {"key": "Ctrl+D"}, {"type": "text"},
//              {"rect_of": "status", "is": "tour.targetRect"}, {"rect_of": ["panels", "help"], "is": "tour.targetRect"},
//              {"key_press": "W"}, {"key_release": "W"},
//              {"expect": "root.isOpen.camera", "why": "the camera is open by default"},
//              {"no_overflow": true}, {"no_cut": true}, {"smallest_text": 13}, {"elided_at_most": 4}, {"wait_until": "mavlink.connected", "at_most": 20000},
//              {"drag_item": "rightDock", "dx": 260, "duration": 1000}, {"shot": "ekran/01.png"},
//              {"slide_item": "route_seek", "from": 0.2, "to": 0.8},
//              {"hold_item": "stick_right", "at": [0, -40]}, {"let_go": true},
//              {"measure_start": "empty"}, {"measure_end": true}, {"measure_save": "olcum/x.json"},
//              {"send_udp": "../data/mavlink/v2_px4.bin", "port_expr": "mavlink.port"},
//              {"sim_status": "../samples/sim/kosu.jsonl"},
//              {"print": "a note"}, {"quit": 0},
//              {"sample": "SAGLIK", "values": [["t", "mavlink.health.t", 3], ["q", "mavlink.health.link.quality"],
//                                              ["durum", "root.statusItems[name=Bağlantı].level"]]}]}
// "sample" prints values read in C++ (properties, maps, lists; [key=value] picks a list's item), without compiling or
// running QML: a measured run's own printing must not cost what it measures (spec 14a). "qml" compiles its expression
// anew each time.
// Relative file names are taken from the output folder (--cikti), except send_udp's and sim_status's: from the scenario's
// folder.
#pragma once

#include <QHash>
#include <QTimer>
#include <QJsonArray>
#include <QObject>
#include <QQmlEngine>
#include <QQuickWindow>

class Metrics;

class ScenarioDriver : public QObject
{
	Q_OBJECT

public:
	ScenarioDriver(QQmlEngine *engine, QQuickWindow *window, Metrics *metrics, const QString &outputDir,
		       QObject *parent = nullptr);
	bool load(const QString &file);
	static void watchQmlWarnings(); // before the QML is loaded: QML warnings fail the scenario
	void begin();

	// "mavlink.health.link.quality", "root.statusItems[name=Bağlantı].level": a context property or root, then
	// properties, map keys, a list's item; invalid when a part is missing
	QVariant readPath(const QString &path) const;
	static QString sampleText(const QVariant &value, int decimals);

	// Visible items that stick out of the window (not counting the parts an ancestor clips), as "name x,y w×h".
	static QStringList overflowing(QQuickWindow *window);
	// Visible texts and buttons that cannot be read or reached whole: cut by an ancestor that does not scroll that way,
	// painted wider than their own button, or buttons lying over each other.
	static QStringList cutItems(QQuickWindow *window);
	// Visible texts smaller than pixels, as "size \"text\""; elided: the visible texts that end in "…" instead.
	static QStringList smallTexts(QQuickWindow *window, int pixels);
	static QStringList elidedTexts(QQuickWindow *window);

private:
	void step();
	void fail(const QString &why);
	QString path(const QString &name) const;

	QQmlEngine *_engine;
	QQuickWindow *_window;
	Metrics *_metrics;
	QString _outputDir, _scenarioDir;
	QJsonArray _steps;
	int _index{0};
	QPoint _held; // where "hold_item" keeps the button pressed
	int _failures{0};
	QVariantMap _extra; // extra fields for the measurement file ("note")
	// "send_udp" with "every_ms": the same datagram again and again, as PX4 and the PX4 bridge send theirs,
	// until "stop_udp" names the file (or the scenario ends); by the file's name
	QHash<QString, QTimer *> _senders;
};
