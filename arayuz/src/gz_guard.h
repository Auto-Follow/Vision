// A gate for gz-transport callbacks (29.11). gz-transport copies a topic's handlers under its lock and calls them
// outside it (NodeShared::CheckHandlerInfo, TriggerCallbacks), so a callback can still run after its node unsubscribed
// or was destroyed: on closing in the sim, with Gazebo's poses coming ~60 a second, a reader's callback wrote into a
// reader already destroyed ("double free or corruption"). Every callback goes through the gate; the owner's destructor
// closes it first: a callback already running finishes before close() returns, none runs after. The gate lives as
// long as the handlers' copies of the callback (shared_ptr).
#pragma once

#include <functional>
#include <memory>
#include <mutex>

class GzGuard
{
public:
	// the callback for Node::Subscribe: owner->method(msg) while the gate is open
	template <typename Message, typename Owner>
	static std::function<void(const Message &)> wrap(const std::shared_ptr<GzGuard> &guard, Owner *owner,
			void (Owner::*method)(const Message &))
	{
		return [guard, owner, method](const Message & msg) {
			std::lock_guard<std::mutex> lock(guard->_lock);

			if (guard->_open) { (owner->*method)(msg); }
		};
	}

	void close()
	{
		std::lock_guard<std::mutex> lock(_lock);
		_open = false;
	}

private:
	std::mutex _lock;
	bool _open{true};
};
