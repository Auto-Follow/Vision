// The commits of the two repositories on the Kurulum page (rule 6: the Autopilot and Vision commits of a trial carry the
// same tez-* tag). git is only asked, in processes of their own (the window never waits): nothing is changed, nothing
// is fetched.
//   the nearest tez-* tag below each commit → on the same tag, ahead of the same one, or two different ones
#pragma once

#include <QObject>
#include <QProcess>
#include <QVariantMap>

class RepoVersions : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool running READ running NOTIFY changed)
	Q_PROPERTY(QVariantMap autopilot READ autopilot NOTIFY changed) // {path, branch, commit, tags, after, error}
	Q_PROPERTY(QVariantMap vision READ vision NOTIFY changed)
	Q_PROPERTY(QVariantMap tagLine READ tagLine NOTIFY changed)     // {text, level}: 0 good, 1 information, 2 warning
	Q_PROPERTY(QString finishedAt READ finishedAt NOTIFY changed)

public:
	explicit RepoVersions(QObject *parent = nullptr);
	~RepoVersions() override;

	bool running() const { return _autopilotGit.state() != QProcess::NotRunning || _visionGit.state() != QProcess::NotRunning; }
	QVariantMap autopilot() const { return _autopilot; }
	QVariantMap vision() const { return _vision; }
	QVariantMap tagLine() const { return _tagLine; }
	QString finishedAt() const { return _finishedAt; }

	Q_INVOKABLE void read(const QString &autopilotDir, const QString &visionDir);

	// the script's lines -> {branch, commit, tags, after, error}; public for the tests
	static QVariantMap parse(const QByteArray &out);
	static QVariantMap compare(const QVariantMap &autopilot, const QVariantMap &vision);

signals:
	void changed();

private:
	void watch(QProcess &git, QVariantMap &repo);
	void done();

	QProcess _autopilotGit, _visionGit;
	QVariantMap _autopilot, _vision, _tagLine;
	QString _finishedAt;
};
