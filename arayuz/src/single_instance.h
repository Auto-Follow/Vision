// One interface at a time on a Vision status port. UDP gives every packet to one listener only, so a second window on
// the same port would take the first one's live values away. Other ports (tests, a bench copy) are free to open.
#pragma once

class SingleInstance
{
public:
	static constexpr int WAIT_MS = 2500; // an interface that is just closing still holds the name for a moment

	// Takes the name of that port; the kernel frees it when the process ends, also after a crash (no file stays).
	explicit SingleInstance(int statusPort, int waitMs = WAIT_MS);
	~SingleInstance();
	SingleInstance(const SingleInstance &) = delete;
	SingleInstance &operator=(const SingleInstance &) = delete;

	bool alreadyOpen() const { return _alreadyOpen; }
	// Says it: one line in the terminal, and a small window when there is a screen; returns the exit code
	static int tell(bool withWindow);

private:
	int _fd{-1};
	bool _alreadyOpen{false};
};
