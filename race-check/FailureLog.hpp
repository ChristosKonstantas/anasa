#ifndef FAILURE_LOG_HPP
#define FAILURE_LOG_HPP

#include <atomic>
#include <mutex>
#include <string>

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class FailureLog                                    */
    /*---------------------------------------------------------------------------*/
    /* Collects check failures from any thread of a stress scenario.            */
    /* Only the first message is kept. failed() is lock-free so hot loops can    */
    /* stop early once a failure was recorded.                                   */
    /*---------------------------------------------------------------------------*/
    class FailureLog
    {
    public:
        FailureLog();

        FailureLog(const FailureLog&) = delete;
        FailureLog& operator=(const FailureLog&) = delete;
        FailureLog(FailureLog&&) = delete;
        FailureLog& operator=(FailureLog&&) = delete;

        void        record(const std::string& message);
        bool        failed() const noexcept;
        std::string first() const;

    private:
        mutable std::mutex _mutex;
        std::string        _first;
        std::atomic<bool>  _failed;
    };

} // namespace anasa

#endif // FAILURE_LOG_HPP