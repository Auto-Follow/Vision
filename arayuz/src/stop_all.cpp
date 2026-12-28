#include "stop_all.h"

#include "camera_source.h" // nowMs
#include "process_finder.h"
#include "records.h"
#include "sim_helpers.h"

#include <QVariantMap>

#include <algorithm>
#include <cstdio>

#include <signal.h>


namespace
{
const QStringList ORDER = {"kayit", "zincir", "px4", "gazebo", "yardimcilar"};

bool over(StopPlan::State state)
{
	return state == StopPlan::Done || state == StopPlan::Failed;
}
}

// --- StopPlan -------------------------------------------------------------------------------------------------------

QStringList StopPlan::stepsFor(Purpose purpose, const Facts &facts)
{
	QStringList ids;

	// the opening's Durdur stops only while PX4 does not run: a PX4 that came after the question (a sim started from
	// a terminal) makes everything it lists part of a live sim (review O1)
	if (purpose == Leftovers && facts.px4) { return ids; }

	if (facts.recording) { ids << "kayit"; }

	if (facts.chain && (purpose == AppClose || !facts.chainReplay)) { ids << "zincir"; }

	const bool px4 = facts.px4 && purpose != Leftovers;

	if (px4) { ids << "px4"; }

	// PX4's Gazebo may come into sight late: waited for all the same
	if (facts.gazebo || px4) { ids << "gazebo"; }

	if (facts.helpers > 0) { ids << "yardimcilar"; }

	return ids;
}

bool StopPlan::leftovers(const Facts &facts)
{
	return !facts.px4 && (facts.recording || (facts.chain && !facts.chainReplay) || facts.helpers > 0);
}

int StopPlan::phaseOf(const QString &id)
{
	return std::min(int(ORDER.indexOf(id)), 3); // Gazebo and the helpers together
}

bool StopPlan::runs(const QString &id, const Facts &facts) const
{
	if (id == "kayit") { return facts.recording; }

	if (id == "zincir") { return facts.chain && (_purpose == AppClose || !facts.chainReplay); }

	if (id == "px4") { return facts.px4; }

	if (id == "gazebo") { return facts.gazebo; }

	return facts.helpers > 0;
}

double StopPlan::waitOf(const QString &id)
{
	if (id == "kayit") { return RECORD_WAIT_MS; }

	if (id == "zincir") { return CHAIN_WAIT_MS; }

	if (id == "px4") { return PX4_WAIT_MS; }

	return HELPER_WAIT_MS;
}

QList<StopPlan::Action> StopPlan::begin(Purpose purpose, const Facts &facts, double nowMs)
{
	_purpose = purpose;
	_steps.clear();

	for (const QString &id : stepsFor(purpose, facts)) { _steps << Step{id}; }

	_active = !_steps.isEmpty();
	QList<Action> actions;

	// OrphanWatch closes Gazebo only in a sim of ours: "Simi kapat" made a sim opened elsewhere ours before PX4's Ctrl+C,
	// so that its helpers also stop when it is gone (HelperWatch); again at Gazebo's turn (below)
	if (std::any_of(_steps.begin(), _steps.end(), [](const Step & s) { return s.id == "px4"; })) {
		actions << Action{"own_sim", "gazebo"};
	}

	return actions + tick(facts, nowMs);
}

QList<StopPlan::Action> StopPlan::tick(const Facts &facts, double nowMs)
{
	QList<Action> actions;

	if (!_active) { return actions; }

	for (Step &s : _steps) { // in order: a step that ends here lets the next phase start in the same tick
		const int phase = phaseOf(s.id);
		const bool earlierOver = std::all_of(_steps.begin(), _steps.end(), [phase](const Step & o) {
			return phaseOf(o.id) >= phase || over(o.state);
		});

		if (s.state == Waiting) {
			if (!earlierOver) { continue; }

			s.startMs = nowMs;

			if (!runs(s.id, facts)) { // gone meanwhile (a helper the sim's closing stopped, PX4 closed by hand)
				s.state = Done;
				continue;
			}

			s.state = Stopping;

			if (s.id == "gazebo") { actions << Action{"own_sim", s.id}; } // OrphanWatch's rule from here
			else { actions << Action{"interrupt", s.id}; }

			continue;
		}

		if (over(s.state)) { continue; }

		if (!runs(s.id, facts)) {
			s.state = Done;
		} else if (s.id == "gazebo") {
			if (nowMs - s.startMs >= GAZEBO_WAIT_MS) { s.state = Failed; } // OrphanWatch sent its SIGTERM long ago
		} else if (s.id == "kayit") {
			// never SIGTERM: sim_kayit ignores it while it ends, and a killed one leaves half a summary (review K3)
			if (nowMs - s.startMs >= RECORD_WAIT_MS) { s.state = Failed; }
		} else if (s.state == Stopping && nowMs - s.startMs >= waitOf(s.id)) {
			s.state = Terminating;
			s.termMs = nowMs;
			actions << Action{"terminate", s.id};
		} else if (s.state == Terminating && nowMs - s.termMs >= TERM_WAIT_MS) {
			s.state = Failed;
		}
	}

	_active = !std::all_of(_steps.begin(), _steps.end(), [](const Step & s) { return over(s.state); });
	return actions;
}

bool StopPlan::failed() const
{
	return std::any_of(_steps.begin(), _steps.end(), [](const Step & s) { return s.state == Failed; });
}

// --- StopAll --------------------------------------------------------------------------------------------------------

StopAll::StopAll(ProcessFinder *finder, SimHelpers *helpers, Records *records, SimControl *simControl, QObject *parent)
	: QObject(parent), _finder(finder), _helpers(helpers), _records(records), _simControl(simControl)
{
	_timer.setInterval(TICK_MS);
	connect(&_timer, &QTimer::timeout, this, &StopAll::tick);
	// the lists follow what runs
	connect(_finder, &ProcessFinder::changed, this, &StopAll::changed);
	connect(_helpers, &SimHelpers::changed, this, &StopAll::changed);
	connect(_records, &Records::jobsChanged, this, &StopAll::changed);
}

StopPlan::Facts StopAll::facts() const
{
	StopPlan::Facts f;
	f.recording = _finder->isRunning("sim_kayit") || _records->jobRunning("sim_kayit");
	f.chain = _finder->isRunning("vision_zinciri");
	f.chainReplay = f.chain && chainReplay();
	f.px4 = _finder->px4Running();
	f.gazebo = _finder->gzServer() || _finder->isRunning("gz_gui");
	f.helpers = _helpers->running().size();
	return f;
}

bool StopAll::chainReplay() const
{
	const qsizetype live = _finder->chains(false).size(), replays = _finder->chains(true).size();
	return live == 0 ? replays > 0 : _replaying && live + replays == 1; // the status: one chain's, not known whose of two
}

int StopAll::interruptFedChains()
{
	return chainReplay() ? 0 : _finder->signalLiveChains(SIGINT);
}

void StopAll::setReplaying(bool replaying)
{
	if (replaying == _replaying) { return; }

	_replaying = replaying;
	emit changed();
}

void StopAll::setRecordText(const QString &text)
{
	if (text == _recordText) { return; }

	_recordText = text;
	emit changed();
}

void StopAll::setChainText(const QString &text)
{
	if (text == _chainText) { return; }

	_chainText = text;
	emit changed();
}

bool StopAll::anything(int purpose) const
{
	const StopPlan::Facts f = facts();
	return purpose == StopPlan::Leftovers ? StopPlan::leftovers(f) : !StopPlan::stepsFor(StopPlan::Purpose(purpose), f).isEmpty();
}

QString StopAll::textOf(const QString &id, int purpose) const
{
	if (id == "kayit") { return "Kayıt " + (_recordText.isEmpty() ? QStringLiteral("(sim_kayit)") : _recordText); }

	if (id == "zincir") {
		const QString played = QStringLiteral(" (kayıttan oynatma)");
		const QStringList live = _finder->chains(false), replays = _finder->chains(true);

		if (live.size() + replays.size() > 1) { // the ones that stop, each by its own name: the window's is one's of them
			QStringList names = live;

			for (const QString &n : purpose == StopPlan::AppClose ? replays : QStringList()) { names << n + played; }

			return "Vision zinciri: " + names.join(", ");
		}

		const QString name = !_chainText.isEmpty() ? _chainText : _finder->detailOf("vision_zinciri");
		return "Vision zinciri: " + (name.isEmpty() ? QStringLiteral("vision_zinciri") : name) + (chainReplay() ? played : QString());
	}

	if (id == "px4") { return "PX4"; }

	if (id == "gazebo") { return "Gazebo"; }

	return QStringLiteral("Sim yardımcıları (%1)").arg(_helpers->running().size());
}

QVariantList StopAll::listFor(int purpose) const
{
	const StopPlan::Facts f = facts();
	QVariantList list;
	QStringList ids = StopPlan::stepsFor(StopPlan::Purpose(purpose), f);

	if (purpose == StopPlan::Leftovers && !StopPlan::leftovers(f)) { ids.clear(); }

	// PX4 and its Gazebo are one line in the questions: "Sim: PX4 + Gazebo" (the steps show them one by one)
	const bool px4 = ids.contains("px4");

	for (const QString &id : ids) {
		QString text = textOf(id, purpose);

		if (id == "px4") { text = f.gazebo ? "Sim: PX4 + Gazebo" : "Sim: PX4"; }
		else if (id == "gazebo" && (px4 || !f.gazebo)) { continue; }
		else if (id == "gazebo") { text = "Sim: Gazebo"; }

		list << QVariantMap{{"id", id}, {"text", text}, {"stops", true}, {"note", ""}};
	}

	// started from Kayıtlar; they end by themselves and are not stopped (a stopped one leaves half its files)
	if (purpose == StopPlan::AppClose && !list.isEmpty()) {
		if (_records->jobRunning("sim_ozet")) {
			list << QVariantMap{{"id", "sim_ozet"}, {"text", "Özet yazılıyor (sim_ozet)"}, {"stops", false}, {"note", "durdurulmaz, kendisi biter"}};
		}

		if (_records->jobRunning("sim_karsilastir")) {
			list << QVariantMap{{"id", "sim_karsilastir"}, {"text", "Karşılaştırma sürüyor (sim_karsilastir)"}, {"stops", false},
				{"note", "durdurulmaz, kendisi biter"}};
		}
	}

	return list;
}

QString StopAll::summary(int purpose) const
{
	const StopPlan::Facts f = facts();
	QStringList lines{QStringLiteral("Sırayla durur:")};

	for (const QString &id : StopPlan::stepsFor(StopPlan::Purpose(purpose), f)) {
		if (id == "kayit") { lines << "• " + textOf(id, purpose) + ": özetini yazana dek beklenir"; }
		else if (id == "zincir") { lines << "• " + textOf(id, purpose); }
		else if (id == "px4") { lines << "• PX4: Ctrl+C (SIGINT), \"PX4 SITL\" penceresinde pxh>'te Ctrl+C'ye basmakla aynı"; }
		else if (id == "gazebo") { lines << "• Gazebo: PX4 kapandıktan 5 sn sonra"; }
		else { lines << "• " + textOf(id, purpose) + ": PX4 kapanınca"; }
	}

	if (purpose != StopPlan::AppClose && f.chain && (f.chainReplay || !_finder->chains(true).isEmpty())) { lines << "Kayıttan oynatılan zincir durmaz."; }

	return lines.join('\n');
}

QVariantList StopAll::steps() const
{
	QVariantList list;
	const double now = nowMs();

	for (const StopPlan::Step &s : _plan.steps()) {
		const int seconds = s.startMs >= 0 ? int((now - s.startMs) / 1000) : 0;
		QString note;

		switch (s.state) {
		case StopPlan::Waiting:
			note = "bekliyor";
			break;

		case StopPlan::Stopping:
			note = s.id == "kayit" ? QStringLiteral("Ctrl+C gönderildi, özetini yazıyor… %1 sn").arg(seconds)
			       : s.id == "gazebo" ? QStringLiteral("PX4'ten 5 sn sonra Ctrl+C, 5 sn sonra SIGTERM… %1 sn").arg(seconds)
			       : QStringLiteral("Ctrl+C gönderildi… %1 sn").arg(seconds);
			break;

		case StopPlan::Terminating:
			note = QStringLiteral("%1 sn'de durmadı: SIGTERM gönderildi").arg(int(StopPlan::waitOf(s.id) / 1000));
			break;

		case StopPlan::Done:
			note = s.termMs >= 0 ? QStringLiteral("SIGTERM ile durdu") : QStringLiteral("durdu");
			break;

		case StopPlan::Failed:
			note = s.id == "kayit" ? QStringLiteral("%1 sn'de bitmedi (özetini yazıyor olabilir; dokunulmadı), sıradakilere geçildi")
			       .arg(int(StopPlan::RECORD_WAIT_MS / 1000))
			       : QStringLiteral("durmadı");
			break;
		}

		list << QVariantMap{{"id", s.id}, {"text", _texts.value(s.id, textOf(s.id, _plan.purpose()))}, {"state", int(s.state)}, {"note", note}};
	}

	return list;
}

QString StopAll::prefix() const
{
	return _plan.purpose() == StopPlan::SimClose ? QStringLiteral("Simi kapat: ")
	       : _plan.purpose() == StopPlan::Leftovers ? QStringLiteral("Kalanları durdur: ") : QStringLiteral("Kapatma: ");
}

void StopAll::begin(int purpose)
{
	if (_plan.active()) { return; }

	_texts.clear();

	for (const QString &id : ORDER) { _texts[id] = textOf(id, purpose); }

	const QList<StopPlan::Action> actions = _plan.begin(StopPlan::Purpose(purpose), facts(), nowMs());

	for (const auto &a : actions) { apply(a); }

	if (_plan.active()) {
		_timer.start();
	} else {
		emit event(prefix() + "durdurulacak bir şey yok", 1);
		emit finished(purpose, true);
	}

	emit changed();
}

void StopAll::tick()
{
	const QList<StopPlan::Step> before = _plan.steps();
	const QList<StopPlan::Action> actions = _plan.tick(facts(), nowMs());

	for (const auto &a : actions) { apply(a); }

	for (int i = 0; i < before.size(); i++) {
		const StopPlan::Step &s = _plan.steps()[i];

		if (s.state == before[i].state) { continue; }

		if (s.state == StopPlan::Done && before[i].state != StopPlan::Waiting) {
			emit event(prefix() + _texts.value(s.id) + " durdu", 0);
		} else if (s.state == StopPlan::Failed) {
			emit event(prefix() + _texts.value(s.id) + (s.id == "kayit"
				   ? QStringLiteral(" %1 sn'de bitmedi: özetini yazıyor olabilir, dokunulmadı; sıradakilere geçildi")
				   .arg(int(StopPlan::RECORD_WAIT_MS / 1000)) : QStringLiteral(" durmadı (SIGTERM'den sonra da çalışıyor)")), 3);
		}
	}

	emit changed(); // the seconds in the steps' notes

	if (!_plan.active()) {
		_timer.stop();
		emit event(prefix() + (_plan.failed() ? QStringLiteral("durmayanlar var") : QStringLiteral("hepsi durdu")),
			   _plan.failed() ? 3 : 0);
		emit finished(_plan.purpose(), !_plan.failed());
	}
}

void StopAll::apply(const StopPlan::Action &action)
{
	if (action.verb == "own_sim") {
		_simControl->closingByUs();
		return;
	}

	const bool term = action.verb == "terminate";
	const QString &id = action.step;
	auto signalKind = [this, term](const QString & kind) { return term ? _finder->terminate(kind) : _finder->interrupt(kind); };
	const QString name = _texts.value(id, textOf(id, _plan.purpose()));
	const QString how = term ? QStringLiteral("%1 sn'de durmadı: SIGTERM gönderildi").arg(int(StopPlan::waitOf(id) / 1000))
			    : QStringLiteral("Ctrl+C (SIGINT) gönderildi");

	if (id == "kayit") {
		// one started from a terminal is found; one the window started is also a watched job (its own Ctrl+C button).
		// Only Ctrl+C: the plan never sends it SIGTERM
		if (_finder->interrupt("sim_kayit") == 0) { _records->interruptJob("sim_kayit"); }

		emit event(prefix() + QStringLiteral("kayıt durduruluyor: sim_kayit'e Ctrl+C (SIGINT); özetini yazana dek beklenir"), 1);
		return;
	}

	if (id == "zincir") {
		if (_plan.purpose() == StopPlan::AppClose) { signalKind("vision_zinciri"); }
		else { _finder->signalLiveChains(term ? SIGTERM : SIGINT); }
	} else if (id == "px4") {
		signalKind("px4");
	} else if (id == "yardimcilar") {
		for (const QString &kind : _helpers->running()) {
			if (term) { _helpers->terminate(kind); }
			else { _helpers->stop(kind); }
		}
	}

	emit event(prefix() + name + ": " + how, term ? 2 : 1);
}

void StopAll::say(const QString &text)
{
	// a closed terminal answers EIO (SIGPIPE is caught: SignalWatch); nothing to do about it
	fprintf(stdout, "%s\n", qPrintable(text));
	fflush(stdout);
}
