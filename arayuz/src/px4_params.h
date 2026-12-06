// Kurt's settings on the Takip modu card (kurtk, 05.12), in the sim only: read from PX4 and written to it with PX4's own
// client program, as px4_command.h does for commander: "px4-param --instance <n> show <prefix>*", "show -c <prefix>*",
// "set <NAME> <value> fail", "reset <NAME>" are what typing "param show AF_*" ... in pxh> does. No MAVLink link is
// opened, so QGroundControl stays the only ground station (real flight: QGC's Parameters page, never this).
//
// Which parameters are his is data, not code (kartaf, 06.12): the param_prefix of his option in the catalogue (Autopilot
// tez/sim/bloklar/takip_modu.yaml, AF_ on 06.12) is given as prefix; every parameter of PX4 or of the build's
// parameters.json beginning with it is on the card (cardRows), one he adds without a line in the catalogue too.
//
// PX4 v1.17.0, read in its code (src/lib/parameters, src/systemcmds/param):
//  - a value set is kept in rootfs/parameters.bson by PX4 itself 0.3-2 s later (autosave.cpp) and imported again at the
//    next start (ROMFS/px4fmu_common/init.d-posix/rcS:67-73); only another airframe (SYS_AUTOSTART) resets them all
//    (rcS:110-126). So a change stays when the sim is opened again: the card says which settings differ.
//  - "differs from the default" is PX4's "changed" list (show -c: the values set, its user_config), not the "+" of
//    "param show": parameters.cpp:379 compares floats without fabs, so a float below its default shows no "+".
//  - "param reset" goes back to the default of this setup: the airframe's "param set-default" (the sim's AF_TRK_ANG 35,
//    AF_TGT_HGT 0.86), else the firmware's (parameters.json).
//  - "param set" does not check the limits: they are checked here, from the build's parameters.json, before sending.
// Kurt's module reads its parameters again within 1 s of a change (AutoFollow.hpp: parameter_update every 1 s): live.
// Only names beginning with the prefix and in parameters.json are ever sent (his module's); anything else is refused here,
// and nothing is read or sent without a prefix.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <limits>

class Px4Params : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString prefix READ prefix WRITE setPrefix NOTIFY targetChanged) // his parameters' (the catalogue's)
	Q_PROPERTY(bool available READ available NOTIFY targetChanged)   // px4-param of the target's build was found
	Q_PROPERTY(bool metaReady READ metaReady NOTIFY targetChanged)   // its parameters.json has the prefix's (the limits)
	Q_PROPERTY(bool metaFile READ metaFile NOTIFY targetChanged)     // its parameters.json was read, with or without them
	Q_PROPERTY(QString clientPath READ clientPath NOTIFY targetChanged)
	Q_PROPERTY(int instance READ instance NOTIFY targetChanged)
	Q_PROPERTY(bool read READ isRead NOTIFY changed)                 // values came from PX4 since the target was set
	Q_PROPERTY(QVariantMap values READ values NOTIFY changed)        // name -> PX4's value now (the prefix's)
	Q_PROPERTY(QStringList changedNames READ changedNames NOTIFY changed) // the names whose value was set (show -c)
	Q_PROPERTY(QStringList known READ known NOTIFY changed)          // the prefix's names PX4 or parameters.json has
	Q_PROPERTY(QVariantMap states READ states NOTIFY changed)        // name -> {state: writing|ok|error|refused, text}
	Q_PROPERTY(int sent READ sent NOTIFY changed)                    // client calls started (tests)
	Q_PROPERTY(int writes READ writes NOTIFY changed)                // of them "set" and "reset"
	Q_PROPERTY(bool busy READ busy NOTIFY changed)
	Q_PROPERTY(QString problem READ problem NOTIFY changed)          // the last reading that failed, "" = none

public:
	static constexpr int TIMEOUT_MS = 5000;  // a client that does not answer (PX4 hangs) is stopped
	static constexpr int QUEUE_MAX = 16;

	// one parameter of parameters.json
	struct Meta {
		QString name, type, units, shortDesc; // type: "Int32" or "Float"
		double min{-std::numeric_limits<double>::infinity()}, max{std::numeric_limits<double>::infinity()};
		double def{0};
		int decimals{-1};                     // decimalPlaces, -1 = not given
		bool rebootRequired{false};           // PX4 reads it at boot only (his AF_ENABLE)
		QList<QPair<int, QString>> choices;   // "values": an enum
	};

	explicit Px4Params(int timeoutMs = TIMEOUT_MS, QObject *parent = nullptr);
	~Px4Params() override;

	// "x + AF_K_DIST [7,7] : 1.0000" lines -> {AF_K_DIST: 1.0}; other lines (the symbols, the count, errors) skipped
	static QVariantMap parseShow(const QString &output);
	// the parameters of parameters.json whose name starts with prefix
	static QHash<QString, Meta> parseMeta(const QByteArray &json, const QString &prefix);
	// The rows of an option's PX4 parameters on its card: the names its params gives (named, in the catalogue's order,
	// with its Turkish line, lines), then every known name beginning with prefix that it does not give, by name, with
	// PX4's shortDesc (meta). Each row: {name, what, extra (no line in the catalogue), missing}. Missing: a name of the
	// catalogue that is not known while some of this option's names are (a known name of another option says nothing).
	static QVariantList rowsOf(const QStringList &named, const QVariantMap &lines, const QString &prefix, const QStringList &known,
				   const QHash<QString, Meta> &meta);
	// a value typed on the card ("0,8" or "0.8") against PX4's limits: {ok, value, text (for param set), why (Turkish)}
	static QVariantMap checkValue(const Meta &meta, const QString &typed);
	// a number with a decimal comma: decimals >= 0 fixed; < 0 trimmed (at most 4), keeping at least keep decimals
	static QString numberText(double value, int decimals, int keep = 0);
	// the unit as the card writes it ("1/s" -> "1/sn", "deg" -> "°")
	static QString unitText(const QString &units);
	// the value for "param set": C locale, a float always with a point ("1.0", "0.8", "13.13")
	static QString setText(const Meta &meta, double value);

	QString prefix() const { return _prefix; }
	// a new prefix ("" or not of PX4's form "AF_": none) reads parameters.json again and forgets the values
	void setPrefix(const QString &prefix);
	bool available() const { return !_client.isEmpty(); }
	bool metaReady() const { return !_meta.isEmpty(); }
	// durum_diger (06.12): metaFile without metaReady is a build without Kurt's module (no AF_ in its parameters.json)
	bool metaFile() const { return _metaFile; }
	QString clientPath() const { return _clientPath; }
	int instance() const { return _instance; }
	bool isRead() const { return _read; }
	QVariantMap values() const { return _values; }
	QStringList changedNames() const { return _changed; }
	QStringList known() const;
	QVariantMap states() const { return _states; }
	int sent() const { return _sent; }
	int writes() const { return _writes; }
	bool busy() const { return _process.state() != QProcess::NotRunning || !_queue.isEmpty(); }
	QString problem() const { return _problem; }

	// the PX4 that runs (its Autopilot folder and instance), as Px4Command::setTarget; another target forgets the values
	Q_INVOKABLE void setTarget(const QString &autopilotDir, int instance);
	// reads the values and the changed list again (not when such a reading already waits)
	Q_INVOKABLE void refresh();
	// PX4 stopped: no values, no row states, nothing waiting
	Q_INVOKABLE void forget();
	// 1 = sent (then read back), 0 = refused (the row says why; nothing went to PX4)
	Q_INVOKABLE int write(const QString &name, const QString &typed);
	Q_INVOKABLE int reset(const QString &name);
	Q_INVOKABLE QVariantMap check(const QString &name, const QString &typed) const;
	// rowsOf for an option of a catalogue card (its params, its order in __order__, its param_prefix), with this build's
	// shortDesc; known: the names PX4 is known to have (this object's known, the bridge's values)
	Q_INVOKABLE QVariantList cardRows(const QVariantMap &card, const QString &option, const QStringList &known) const;
	// {name, type, units, unitText, min, max, hasMin, hasMax, decimals, def, shortDesc, rebootRequired, values: [{value,
	// text}], range}
	Q_INVOKABLE QVariantMap meta(const QString &name) const;
	// the row's value: "0,50 1/sn", "35,0°", "0 · Off (warning only)"; "—" when none
	Q_INVOKABLE QString valueText(const QString &name, const QVariant &value) const;
	// a value in the events and messages: "0,5", "1,0", "40", "2"
	Q_INVOKABLE QString shortText(const QString &name, double value) const;
	// e.g. "px4-param --instance 0 set AF_K_DIST 1.0 fail"
	Q_INVOKABLE QString commandLine(const QStringList &words) const;

signals:
	void changed();
	void targetChanged();
	void report(const QString &text, int kind); // a line for Olaylar; kind: 1 information, 2 warning, 3 fault

private:
	enum class Kind { Show, Changed, Set, Reset };
	struct Job {
		Kind kind;
		QStringList words;
		QString name;
	};
	struct Pending {   // a set or reset waiting for the read-back
		bool reset{false};
		double asked{0}, before{0};
		bool hadBefore{false};
		bool failed{false};
	};

	bool allowed(const QString &name, QString *why) const;
	void loadMeta();
	void enqueue(const Job &job);
	void startNext();
	void finished(int code, bool crashed);
	void settle(bool readOk);
	void setState(const QString &name, const QString &state, const QString &text);

	QString _prefix, _client, _clientPath, _metaPath;
	QDateTime _metaTime;
	int _instance{0};
	int _timeoutMs;
	QHash<QString, Meta> _meta;
	bool _metaFile{false};
	QProcess _process;
	QTimer _timer;
	bool _timedOut{false};
	QList<Job> _queue;
	Job _current;
	bool _read{false};
	QVariantMap _values, _states, _readValues;
	QStringList _changed, _readChanged;
	bool _showOk{false}, _changedOk{false};
	QHash<QString, Pending> _pending;
	int _sent{0}, _writes{0};
	QString _problem;
};
