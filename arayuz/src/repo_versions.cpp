#include "repo_versions.h"

#include <QDateTime>
#include <QStringList>

namespace
{
// Vision and Autopilot lie inside the umbrella repository: a folder that is no repository of its own must not answer
// with the umbrella's commit. tez-base-* marks PX4's version, not a trial.
const char *SCRIPT = R"sh(cd -- "$1" 2>/dev/null || { echo "error klasör yok"; exit; }
command -v git >/dev/null || { echo "error git kurulu değil"; exit; }
[ "$(git rev-parse --show-toplevel 2>/dev/null)" = "$(pwd -P)" ] || { echo "error git deposu değil"; exit; }
echo "branch $(git symbolic-ref --short -q HEAD)"
echo "commit $(git rev-parse --short HEAD 2>/dev/null)"
d=$(git describe --tags --long --match 'tez-*' --exclude 'tez-base-*' HEAD 2>/dev/null) || exit 0
d=${d%-g*}
echo "after ${d##*-}"
git tag --sort=creatordate --points-at "${d%-*}^{commit}" --list 'tez-*' | grep -v '^tez-base-' | sed 's/^/tag /'
)sh";

QString nameOf(const QVariantMap &repo)
{
	const int after = repo.value("after").toInt();
	return repo.value("tags").toStringList().last() + (after > 0 ? QStringLiteral(" + %1 commit").arg(after) : QString());
}
}

RepoVersions::RepoVersions(QObject *parent) : QObject(parent)
{
	watch(_autopilotGit, _autopilot);
	watch(_visionGit, _vision);
}

RepoVersions::~RepoVersions()
{
	// ~QProcess kills a git still running and says finished: not into what is already destroyed (as SetupCheck)
	disconnect(&_autopilotGit, nullptr, this, nullptr);
	disconnect(&_visionGit, nullptr, this, nullptr);
}

void RepoVersions::watch(QProcess &git, QVariantMap &repo)
{
	connect(&git, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, &git, &repo] {
		const QString path = repo.value("path").toString();
		repo = parse(git.readAllStandardOutput());
		repo["path"] = path;
		done();
	});
	connect(&git, &QProcess::errorOccurred, this, [this, &repo](QProcess::ProcessError e) {
		if (e != QProcess::FailedToStart) { return; }

		repo["error"] = QStringLiteral("bash çalıştırılamadı");
		done();
	});
}

void RepoVersions::read(const QString &autopilotDir, const QString &visionDir)
{
	if (running()) { return; }

	_autopilot = {{"path", autopilotDir}};
	_vision = {{"path", visionDir}};
	_tagLine.clear();
	_autopilotGit.start("bash", {"-c", SCRIPT, "surum", autopilotDir});
	_visionGit.start("bash", {"-c", SCRIPT, "surum", visionDir});
	emit changed();
}

void RepoVersions::done()
{
	if (running()) { return; } // the other one still answers

	_tagLine = compare(_autopilot, _vision);
	_finishedAt = QDateTime::currentDateTime().toString("HH:mm:ss");
	emit changed();
}

QVariantMap RepoVersions::parse(const QByteArray &out)
{
	QVariantMap repo{{"branch", ""}, {"commit", ""}, {"error", ""}, {"after", 0}};
	QStringList tags;

	for (const QString &line : QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts)) {
		const QString key = line.section(' ', 0, 0), value = line.section(' ', 1).trimmed();

		if (key == "tag") { tags << value; }
		else if (key == "after") { repo["after"] = value.toInt(); }
		else if (repo.contains(key)) { repo[key] = value; }
	}

	if (repo.value("commit").toString().isEmpty() && repo.value("error").toString().isEmpty()) {
		repo["error"] = QStringLiteral("commit okunamadı");
	}

	repo["tags"] = tags;
	return repo;
}

QVariantMap RepoVersions::compare(const QVariantMap &autopilot, const QVariantMap &vision)
{
	const auto line = [](int level, const QString &text) { return QVariantMap{{"level", level}, {"text", text}}; };
	const QString noAutopilot = autopilot.value("error").toString(), noVision = vision.value("error").toString();

	if (!noAutopilot.isEmpty() || !noVision.isEmpty()) {
		QStringList why;

		if (!noAutopilot.isEmpty()) { why << "Autopilot: " + noAutopilot; }

		if (!noVision.isEmpty()) { why << "Vision: " + noVision; }

		return line(1, QStringLiteral("etiketler karşılaştırılamadı (%1)").arg(why.join(", ")));
	}

	const QStringList a = autopilot.value("tags").toStringList(), v = vision.value("tags").toStringList();

	if (a.isEmpty() && v.isEmpty()) { return line(1, QStringLiteral("iki repoda da tez-* etiketi yok")); }

	if (a.isEmpty() || v.isEmpty()) {
		return line(2, a.isEmpty() ? QStringLiteral("Autopilot'ta tez-* etiketi yok, Vision'da %1 var; Autopilot'ta: git fetch --tags").arg(nameOf(vision))
			    : QStringLiteral("Vision'da tez-* etiketi yok, Autopilot'ta %1 var; Vision'da: git fetch --tags").arg(nameOf(autopilot)));
	}

	QString shared; // the newest tag on both: a commit may carry two (nothing changed in that repository in between)

	for (const QString &tag : a) {
		if (v.contains(tag)) { shared = tag; }
	}

	if (shared.isEmpty()) {
		return line(2, QStringLiteral("iki repo farklı etikette: Autopilot %1, Vision %2. Bir deneme için ikisini aynı etikete al")
			    .arg(nameOf(autopilot), nameOf(vision)));
	}

	const int aheadA = autopilot.value("after").toInt(), aheadV = vision.value("after").toInt();

	if (aheadA == 0 && aheadV == 0) { return line(0, QStringLiteral("iki repo da %1 etiketinde ✓").arg(shared)); }

	return line(1, QStringLiteral("iki repoda da son etiket %1; ondan sonra Autopilot'ta %2, Vision'da %3 commit var")
		    .arg(shared).arg(aheadA).arg(aheadV));
}
