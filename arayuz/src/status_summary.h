// The "Durum" lamp group's rules (spec 2, kararlar K6), kept out of QML so they can be tested:
//  - headline: everything well -> one green "Durum"; otherwise the worst item's short name and "+n" for the others.
//  - SpeedWindow: the sim's speed over the last 10 s of Gazebo's own clocks (real time and sim time of its statistics),
//    which turns the lamp yellow below 0.95.
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <deque>
#include <utility>

class StatusSummary : public QObject
{
	Q_OBJECT

public:
	using QObject::QObject;

	// items: [{name, shortName, message, level}], level 0 good, 1 information, 2 warning, 3 fault.
	// Returns {text, level, more}: more = how many other items are a warning or a fault.
	Q_INVOKABLE QVariantMap headline(const QVariantList &items) const;
};

class SpeedWindow
{
public:
	static constexpr double WINDOW_S = 10; // [s] of real time
	static constexpr double SLOW = 0.95;   // below this the sim is slow (spec 2)

	void add(double realS, double simS);   // [s] the times of one statistics message
	double average() const;                // sim time / real time over the window, -1 while less than 1 s is known
	void clear() { _samples.clear(); }

private:
	std::deque<std::pair<double, double>> _samples; // (real, sim)
};
