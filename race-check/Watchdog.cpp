#include "Watchdog.hpp"

#include <cstdlib>
#include <iostream>
#include <utility>

namespace anasa
{
    Watchdog::Watchdog(std::string label, std::chrono::milliseconds limit)
        : _label(std::move(label)),
          _limit(limit),
          _mutex(),
          _disarmed(),
          _isDisarmed(false),
          _thread()
    {
        // Start the thread last: watch() reads every other member.
        _thread = std::thread(&Watchdog::watch, this);
    }

    Watchdog::~Watchdog()
    {
        disarm();
    }

    void Watchdog::disarm()
    {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _isDisarmed = true;
        }

        _disarmed.notify_one();

        if (_thread.joinable())
            _thread.join();
    }

    void Watchdog::watch()
    {
        std::unique_lock<std::mutex> lock(_mutex);

        if (_disarmed.wait_for(lock, _limit, [this] { return _isDisarmed; }))
            return;

        std::cout.flush();
        std::cerr << "\nrace-check: HANG in " << _label << " (no progress for " << _limit.count()
                  << " ms). A thread is blocked for good, most likely a lost wake-up or a deadlock. Aborting.\n";
        std::cerr.flush();

        // Blocked threads cannot be joined, so leave without running destructors.
        std::_Exit(HANG_EXIT_CODE);
    }

} // namespace anasa