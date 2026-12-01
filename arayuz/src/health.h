// The health indicators (spec 11; sa's research, Deneme/saglik_gostergeleri): the telemetry link quality as Mission
// Planner master computes it, QGC's cumulative loss for the details, and what the Sağlık tab shows of PX4's VIBRATION,
// ESTIMATOR_STATUS and a SiK radio's RADIO_STATUS. Pure computation, no clock of its own (times in seconds, steady
// clock, given by the caller): the C++ port of sa's reference saglik_ref.py, whose tests and recorded cases are the
// specification (tests/test_health.cpp, tests/samples/saglik).
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

#include <array>
#include <cmath>
#include <limits>
#include <optional>

namespace health
{
// --- link quality: Mission Planner master (MAVLinkInterface.cs, CurrentState.cs linkqualitygcs) -------------------
constexpr double DECAY_PERIOD_S = 5.0;  // both counters * 0.8, checked when a packet arrives
constexpr float DECAY_FACTOR = 0.8f;
constexpr int LATE_WINDOW = 64;         // a packet up to 64 behind fills a hole counted as lost
constexpr double LATE_MAX_GAP_S = 1.0;  // ... only when the previous packet came less than 1 s before
constexpr double TIMEOUT_S = 10.0;      // 0 after 10 s without a packet

struct Counters {
	quint8 recvSeq{0};
	quint64 mask{0};       // bit n: seq (recvSeq - n - 1) received
	float lost{0}, notLost{0};
	double decayTime{std::numeric_limits<double>::quiet_NaN()}; // NaN = never
	double lastValid{std::numeric_limits<double>::quiet_NaN()};
	int lostEvents{0};     // gaps
	int latePackets{0};    // holes filled by a late packet (out of order: e.g. two links in QGC)
	quint64 frames{0};
};

class LinkQuality
{
public:
	// one frame of (sysid, compid); returns the packets counted as lost by it (-1: a late one filled a hole)
	int onPacket(int sysId, int compId, int seq, double now);
	// linkqualitygcs [%]; -1 = no packet from this sender yet
	int quality(int sysId, int compId, double now) const;
	const Counters *counters(int sysId, int compId) const;
	static int key(int sysId, int compId) { return (sysId << 8) | compId; }

private:
	QHash<int, Counters> _counters;
};

int bars(int quality);       // Mission Planner's HUD: > 20, > 50, > 80
bool cross(int quality);     // a red cross over 0 %

// QGC v5.1.4's loss (MAVLinkProtocol.cc): since the link was opened, for the details only
struct QgcLoss {
	quint64 received{0}, lost{0};
	double runningPercent{0};
	QHash<int, int> lastSeq;
	void onPacket(int sysId, int compId, int seq);
	double percent() const { return received + lost > 0 ? double(lost) / double(received + lost) * 100.0 : 0.0; }
};

// --- levels ---------------------------------------------------------------------------------------------------------
enum Level { None = 0, Good = 1, Warn = 2, Bad = 3 };
Level worst(std::initializer_list<Level> levels);
QString levelName(Level level);     // "none", "good", "warn", "bad" (as the reference)

// --- VIBRATION as PX4 v1.17 fills it (not X/Y/Z: coning, gyro, accel; clipping of IMU 0/1/2) ----------------------
constexpr double ACCEL_VIBE_WARN = 4.905; // m/s^2, Flight Review (0.5 g)
constexpr double ACCEL_VIBE_BAD = 9.81;   // m/s^2 (1 g)

Level accelVibeLevel(double value);
std::optional<qint64> clipIncrease(quint32 now, std::optional<quint32> before); // smaller: PX4 restarted

struct VibrationView {
	double coning{0}, gyro{0}, accel{0};
	Level accelLevel{None};
	std::array<quint32, 3> clipping{};
	std::array<std::optional<qint64>, 3> clippingIncrease{};
	Level clippingLevel{Good};
};
VibrationView vibrationView(double x, double y, double z, const std::array<quint32, 3> &clipping,
			    const std::optional<std::array<quint32, 3>> &previous, bool accelErrorFlag = false,
			    bool px4ClippingWarning = false);

// --- ESTIMATOR_STATUS: test ratios (1 = at the gate, NaN = not fused) and the flags -------------------------------
constexpr double EKF_RATIO_WARN = 0.5;
constexpr double EKF_RATIO_BAD = 1.0;

struct EkfFields {
	float vel{0}, posHoriz{0}, posVert{0}, mag{0}, hagl{0}, tas{0}, posHorizAccuracy{0}, posVertAccuracy{0};
	quint16 flags{0};
};
struct EkfRatio {
	QString field;
	std::optional<double> value; // empty: NaN, not fused
	Level level{None};
};
struct EkfView {
	QVector<EkfRatio> ratios;    // vel, pos_horiz, pos_vert, mag, hagl, tas (as the reference)
	QStringList flagsOn, problems;
	Level flagsLevel{Good}, level{None};
	std::optional<double> posHorizAccuracy, posVertAccuracy;
};
Level ekfRatioLevel(std::optional<double> value);
EkfView ekfView(const EkfFields &f, bool inAir);
QStringList ekfFlagNames();      // in bit order, Mission Planner's names

// --- RADIO_STATUS of a SiK radio (51/68, MAVLink v1) ----------------------------------------------------------------
constexpr int SIK_SYSID = 51, SIK_COMPID = 68;
std::optional<int> sikDbm(int raw);
struct RadioView {
	std::optional<int> localDbm, remoteDbm;
	std::optional<double> localFadeMargin, remoteFadeMargin;
	int txbuf{0}, rxErrors{0}, fixed{0};
};
RadioView radioView(int rssi, int remrssi, int noise, int remnoise, int txbuf, int rxErrors, int fixed);
// Durum's Telsiz (spec 9): the worse of the two fade margins. Below 5 dB a warning: Mission Planner keeps that much of
// the smaller margin back when it estimates the remaining range (CurrentState.cs, DistRSSIRemain). At 0 dB the signal
// is down in the noise and the link is lost (ArduPilot, SiK Radio Advanced Configuration). Not measured on a real radio
// yet. A direction that is not known may be the worse one: it never makes the other one's margin good (None).
constexpr double RADIO_MARGIN_WARN_DB = 5.0, RADIO_MARGIN_LOST_DB = 0.0;
Level radioLevel(const RadioView &v);

// --- age and rate ---------------------------------------------------------------------------------------------------
constexpr double STALE_INTERVALS = 3.0, STALE_MIN_S = 3.0;
bool isStale(double ageS, double nominalIntervalS);

struct IntervalTracker {
	int size{9};
	double last{std::numeric_limits<double>::quiet_NaN()};
	QVector<double> intervals;
	void onMessage(double now);
	double nominal(double defaultS) const; // median of the last intervals
};
}
