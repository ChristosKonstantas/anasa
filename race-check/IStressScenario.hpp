#ifndef I_STRESS_SCENARIO_HPP
#define I_STRESS_SCENARIO_HPP

#include <string_view>

#include "RaceCheckSettings.hpp"
#include "StressResult.hpp"

namespace anasa
{
    /* One concurrent workload. run() owns every thread it starts and joins them before returning. */
    class IStressScenario
    {
    public:
        virtual ~IStressScenario() = default;

        IStressScenario(const IStressScenario&) = delete;
        IStressScenario& operator=(const IStressScenario&) = delete;
        IStressScenario(IStressScenario&&) = delete;
        IStressScenario& operator=(IStressScenario&&) = delete;

        virtual std::string_view name() const = 0;        // Short name used by --only.
        virtual std::string_view description() const = 0; // One line printed before the run.
        virtual StressResult     run(const RaceCheckSettings& settings, int round) = 0;

    protected:
        IStressScenario() = default;
    };

} // namespace anasa

#endif // I_STRESS_SCENARIO_HPP