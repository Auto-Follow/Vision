// The health indicators (spec 11): the telemetry link quality as Mission
// Planner master computes it, QGC's cumulative loss for the details, and what the Sağlık tab shows of PX4's VIBRATION,
// ESTIMATOR_STATUS and a SiK radio's RADIO_STATUS. Pure computation, no clock of its own (times in seconds, steady
// clock, given by the caller): the C++ port of the Python reference saglik_ref.py, whose tests and recorded cases are
// the specification (tests/test_health.cpp, tests/samples/saglik).
#pragma once

#include <QHash>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

#include <algorithm>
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

// --- one sender over two links (task group 12) ------------------------------------------------------------------
// PX4 has a sequence counter per MAVLink instance (mavlink_main.cpp:92): heard over USB and a radio at once it sends
// two sequences, and QGC forwards both (it counts each of its links apart: MAVLinkProtocol.cc _updateCounters per
// mavlinkChannel; Mission Planner too, per port). Over the mix Mission Planner's way counts the other link's frames as
// lost (3 % for a clean USB and a radio losing 5 %). So the frames of a sender are also put into sequences. A frame
// goes to the sequence it continues: the smallest jump forward (at most STREAM_AHEAD), then a repeat, then a late one
// (at most LATE_WINDOW behind); on a tie the sequence of the last frame; else it starts a sequence of its own.
// Two links go back and forth between their sequences all the time (a radio of 1200 B/s: about 15 times a second).
// One link never goes back: a gap longer than STREAM_AHEAD or a restart starts a new sequence once, and the old one is
// dropped after STREAM_FORGET_S (else, when the 8-bit counter comes round to it, it would take a frame of the new one).
// So only going BACK to a sequence heard before counts: TWO_LINKS_RETURNS in TWO_LINKS_WINDOW_S = two links. Then the
// sequences are kept as long as a link may be silent (TIMEOUT_S), their losses so far (counted while they were still
// mixed) are dropped, the better one is shown and each one's quality listed. No return for TWO_LINKS_WINDOW_S = one
// link again, which goes on with its own sequence's counters. A sequence left by its link (the USB cable is pulled) is
// still there when the other link's 8-bit counter comes round to it, once in 256 frames, and takes frames of it: such a
// return does not count (the sequence was silent for longer than STREAM_FORGET_S), what the sequence counted before is
// dropped, and a link silent for LINK_HEARD_S while the other talks is not shown as the better one
// (test_health: twoLinksEndAfterTheUsbCableIsPulled). Until two links are seen nothing changes: one link is
// counted exactly as Mission Planner does (tests: recorded cases, a bad radio, a fast bad link; no return in any).
constexpr int STREAMS = 3;                      // sequences kept per sender
constexpr int STREAM_AHEAD = 64;                // a jump forward of up to this many is a loss in its sequence
constexpr double STREAM_FORGET_S = 1.0;         // one link: a sequence silent this long is dropped
constexpr double TWO_LINKS_WINDOW_S = 10.0;
constexpr int TWO_LINKS_RETURNS = 6;
constexpr double LINK_HEARD_S = 2.0;           // two links: one silent this long is not shown, then counts anew

class LinkQuality
{
public:
	// one frame of (sysid, compid); returns the packets counted as lost by it over every frame of the sender
	// (Mission Planner's way; -1: a late one filled a hole)
	int onPacket(int sysId, int compId, int seq, double now);
	// linkqualitygcs [%]; -1 = no packet from this sender yet. Two links: the better one's
	int quality(int sysId, int compId, double now) const;
	// the counters shown: every frame's; two links: the better sequence's at now (NaN: at the sender's last frame)
	const Counters *counters(int sysId, int compId, double now = std::numeric_limits<double>::quiet_NaN()) const;
	int links(int sysId, int compId) const;                       // 0 = never heard, 1, 2 = two links
	QVector<int> linkQualities(int sysId, int compId, double now) const; // two links: each heard one's, best first
	// for QGC's loss (QgcLoss), which QGC counts per link: the key of the last frame's link. One link: one key (a new one
	// after two links); two links: its sequence's
	int qgcKeyOfLast(int sysId, int compId) const;
	// QGC's losses counted over the mix of two links before they were seen (the last TWO_LINKS_WINDOW_S): taken once
	quint64 takeForgiven();
	static int key(int sysId, int compId) { return (sysId << 8) | compId; }

private:
	struct Stream {
		Counters c;
		int id{0};
	};
	struct Sender {
		Counters all;              // every frame (Mission Planner's way): what one link shows
		QVector<Stream> streams;
		int currentId{0};          // the sequence of the last frame
		int nextId{1};
		QVector<double> returns;   // when a frame went back to a sequence heard before, in the window
		bool twoLinks{false};
		int singleKey{0};          // QGC's key while one link
		int lastSeq{-1};           // ... and its last seq, and what QGC counted lost under it in the window
		QVector<QPair<double, int>> qgcLost;
	};
	static int count(Counters &c, int seq, double now);
	static int qualityOf(const Counters &c, double now);
	void sortInto(Sender &s, int seq, double now);
	QHash<int, Sender> _senders;
	quint64 _forgiven{0};
};

int bars(int quality);       // Mission Planner's HUD: > 20, > 50, > 80
bool cross(int quality);     // a red cross over 0 %

// QGC v5.1.4's loss (MAVLinkProtocol.cc): since the link was opened, for the details only. QGC counts each of its links
// apart; the interface tells two links of a sender only by their sequences (LinkQuality::qgcKeyOfLast)
struct QgcLoss {
	quint64 received{0}, lost{0};
	double runningPercent{0};
	QHash<qint64, int> lastSeq;
	void onPacket(int sysId, int compId, int seq, int link = 0);
	void forgive(quint64 n) { lost -= std::min(n, lost); } // losses that were the other link's frames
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

// --- GPS (PX4's sensor_gps, GPS_RAW_INT) -----------------------------------------------------------------------------
// The limits are PX4's own defaults for using the GPS (ekf2/params_gnss.yaml: EKF2_REQ_FIX 3D, EKF2_REQ_NSATS 6,
// EKF2_REQ_PDOP 2.5). HDOP is never larger than PDOP, so an HDOP over 2.5 is a PDOP over it too.
constexpr int GPS_FIX_3D = 3, GPS_MIN_SATELLITES = 6;
constexpr double GPS_MAX_DOP = 2.5;
struct GpsFix {
	int fix{0};              // GPS_FIX_TYPE: 0 no GPS, 1 no fix, 2 2D, 3 3D, 4 DGPS, 5 RTK float, 6 RTK fixed, ...
	int satellites{-1};      // used by PX4, -1 = not known
	double hdop{std::numeric_limits<double>::quiet_NaN()};
};
QString gpsFixText(int fix);     // Turkish, short: "GPS yok", "konum yok", "2D", "3D", ...
Level gpsLevel(const GpsFix &g); // Bad: no 3D fix; Warn: few satellites or a high HDOP
// for the screen: {has, text (satellites), satellites, fix, fixText, hdop (text), level}
QVariantMap gpsValue(const GpsFix &g);

// --- age and rate ---------------------------------------------------------------------------------------------------
constexpr double STALE_INTERVALS = 3.0, STALE_MIN_S = 3.0;
// the battery (SYS_STATUS 1 Hz, on a 1200 B/s radio every 3.5 s, rarer when the radio's buffer fills) is old
// after 3 of its intervals, never before 5 s; never after 20 s either: on a radio that loses most of its frames the
// measured interval grows (85 % lost: 3 of them were up to 65 s), and the slowest radio expected (6.5 s) needs 19.5 s
constexpr double BATTERY_STALE_MIN_S = 5.0;
constexpr double BATTERY_STALE_MAX_S = 20.0;
constexpr double GPS_STALE_MIN_S = 5.0, GPS_STALE_MAX_S = 20.0; // PX4 sends it 0.5 to 5 times a second, on the same radio
bool isStale(double ageS, double nominalIntervalS, double minS = STALE_MIN_S,
	     double maxS = std::numeric_limits<double>::infinity());

struct IntervalTracker {
	int size{9};
	double last{std::numeric_limits<double>::quiet_NaN()};
	QVector<double> intervals;
	void onMessage(double now);
	double nominal(double defaultS) const; // median of the last intervals
};
}
