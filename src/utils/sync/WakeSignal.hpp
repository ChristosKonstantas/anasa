#ifndef WAKE_SIGNAL_HPP
#define WAKE_SIGNAL_HPP

#include <atomic>

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class WakeSignal                                    */
    /*---------------------------------------------------------------------------*/
    /* Wakes one consumer thread when producers publish new work.                */
    /*                                                                           */
    /* Threading contract:                                                       */
    /*  - Any number of producer threads call notify().                          */
    /*  - One consumer thread calls epoch() and waitForChange().                 */
    /*  - notify() never locks or allocates, so the audio callback may call it.  */
    /*                                                                           */
    /* Consumer pattern (no lost wake-ups):                                      */
    /*  1. observed = epoch()                                                    */
    /*  2. Check every work source.                                              */
    /*  3. waitForChange(observed)                                               */
    /* Any notify() after step 1 makes step 3 return immediately.                */
    /*---------------------------------------------------------------------------*/
    class WakeSignal
    {
    public:
        WakeSignal() noexcept;

        WakeSignal(const WakeSignal &) = delete;
        WakeSignal &operator=(const WakeSignal &) = delete;
        WakeSignal(WakeSignal &&) = delete;
        WakeSignal &operator=(WakeSignal &&) = delete;

        void notify() noexcept;                                    // Producer: call after publishing the work it signals.
        unsigned epoch() const noexcept;                           // Consumer: read before checking for work.
        void waitForChange(unsigned observedEpoch) const noexcept; // Consumer: blocks until a notify() after observedEpoch.

    private:
        std::atomic<unsigned> _epoch;
    };

} // namespace anasa

#endif // WAKE_SIGNAL_HPP