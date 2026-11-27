#include "status_summary.h"

#include <algorithm>

QVariantMap StatusSummary::headline(const QVariantList &items) const
{
	QVariantMap worst;
	int problems = 0;

	for (const QVariant &v : items) {
		const QVariantMap item = v.toMap();
		const int level = item.value("level").toInt();

		if (level < 2) { continue; }

		problems++;

		if (worst.isEmpty() || level > worst.value("level").toInt()) { worst = item; } // the first of the worst wins
	}

	if (problems == 0) { return {{"text", "Durum"}, {"level", 0}, {"more", 0}}; }

	const QString shortName = worst.value("shortName").toString();
	return {{"text", shortName.isEmpty() ? worst.value("name").toString() : shortName}, {"level", worst.value("level")},
		{"more", problems - 1}};
}

void SpeedWindow::add(double realS, double simS)
{
	// a sim that started again (its clock went back) is a new sim
	if (!_samples.empty() && (simS < _samples.back().second || realS < _samples.back().first)) { _samples.clear(); }

	_samples.emplace_back(realS, simS);

	// keep the newest sample older than the window, so that the window is always covered
	while (_samples.size() > 2 && _samples[1].first <= realS - WINDOW_S) { _samples.pop_front(); }
}

double SpeedWindow::average() const
{
	if (_samples.size() < 2) { return -1; }

	const double real = _samples.back().first - _samples.front().first;
	return real >= 1.0 ? (_samples.back().second - _samples.front().second) / real : -1;
}
