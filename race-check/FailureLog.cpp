#include "FailureLog.hpp"

namespace anasa
{
    FailureLog::FailureLog()
        : _mutex(),
          _first(),
          _failed(false)
    {
    }

    void FailureLog::record(const std::string& message)
    {
        {
            std::lock_guard<std::mutex> lock(_mutex);

            if (_first.empty())
                _first = message;
        }

        _failed.store(true, std::memory_order_release);
    }

    bool FailureLog::failed() const noexcept
    {
        return _failed.load(std::memory_order_acquire);
    }

    std::string FailureLog::first() const
    {
        std::lock_guard<std::mutex> lock(_mutex);

        return _first;
    }

} // namespace anasa