#ifndef STRESS_RESULT_HPP
#define STRESS_RESULT_HPP

#include <string>

namespace anasa
{
    struct StressResult
    {
        bool        passed       = true;
        std::string failure;              // First failed check. Empty when passed.
        long long   operations   = 0;     // Scenario-specific count of checked operations.
        double      milliseconds = 0.0;
    };

} // namespace anasa

#endif // STRESS_RESULT_HPP