#ifndef WATCHDOG_HPP
#define WATCHDOG_HPP

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class Watchdog                                      */
    /*---------------------------------------------------------------------------*/
    /* Last line of defence against a hung scenario. A lost wake-up can leave a  */
    /* thread blocked in WakeSignal::waitForChange() where no rescue notify()    */
    /* reaches it, and join() would then block the whole run forever.            */
    /*                                                                           */
    /* If disarm() is not called before the limit, the watchdog prints the       */
    /* label to stderr and terminates the process with exit code 3, so CI fails  */
    /* with a message instead of timing out silently.                            */
    /*---------------------------------------------------------------------------*/
    class Watchdog
    {
    public:
        Watchdog(std::string label, std::chrono::milliseconds limit);
        ~Watchdog();

        Watchdog(const Watchdog&) = delete;
        Watchdog& operator=(const Watchdog&) = delete;
        Watchdog(Watchdog&&) = delete;
        Watchdog& operator=(Watchdog&&) = delete;

        void disarm();

    private:
        void watch();

        static constexpr int HANG_EXIT_CODE = 3;

        std::string               _label;
        std::chrono::milliseconds _limit;
        std::mutex                _mutex;
        std::condition_variable   _disarmed;
        bool                      _isDisarmed;
        std::thread               _thread;
    };

} // namespace anasa

#endif // WATCHDOG_HPP