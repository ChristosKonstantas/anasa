#include "utils/sync/WakeSignal.hpp"

namespace anasa
{
    static_assert(std::atomic<unsigned>::is_always_lock_free);

    WakeSignal::WakeSignal() noexcept
        : _epoch(0)
    {
    }

    void WakeSignal::notify() noexcept
    {
        // Release publishes the producer's work before the epoch change becomes visible.
        _epoch.fetch_add(1, std::memory_order_acq_rel);
        _epoch.notify_one();
    }

    unsigned WakeSignal::epoch() const noexcept
    {
        return _epoch.load(std::memory_order_acquire);
    }

    void WakeSignal::waitForChange(unsigned observedEpoch) const noexcept
    {
        // Returns at once if the epoch already moved past observedEpoch.
        _epoch.wait(observedEpoch, std::memory_order_acquire);
    }

} // namespace anasa