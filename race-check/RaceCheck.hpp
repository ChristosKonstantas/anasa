#ifndef RACE_CHECK_HPP
#define RACE_CHECK_HPP

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "IStressScenario.hpp"
#include "RaceCheckSettings.hpp"
#include "StressResult.hpp"

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class RaceCheck                                     */
    /*---------------------------------------------------------------------------*/
    /* Command-line driver for the concurrency stress scenarios.                 */
    /*                                                                           */
    /* The scenarios check functional invariants themselves (lost wake-ups,      */
    /* torn data, stalls). Data races and memory errors are reported by the      */
    /* sanitizer runtime the executable was built with:                          */
    /*  - ThreadSanitizer prints "WARNING: ThreadSanitizer: data race" and makes */
    /*    the process exit with code 66.                                         */
    /*  - AddressSanitizer / UBSan abort on the first error.                     */
    /*                                                                           */
    /* Exit code: 0 = every check passed, 1 = a check failed, 2 = bad arguments. */
    /*---------------------------------------------------------------------------*/
    class RaceCheck
    {
    public:
        RaceCheck();

        int run(int argc, char** argv);

    private:
        static void        printUsage();
        static const char* sanitizerName();
        static int         parseInteger(std::string_view text, int minimum, int maximum);

        void               configure(int argc, char** argv);
        void               applyQuickProfile();
        bool               isSelected(const IStressScenario& scenario) const;
        bool               runScenario(IStressScenario& scenario);
        static void        printResult(const IStressScenario& scenario, int round, const StressResult& result);

        RaceCheckSettings                             _settings;
        std::vector<std::string>                      _only;
        std::vector<std::unique_ptr<IStressScenario>> _scenarios;
    };

} // namespace anasa

#endif // RACE_CHECK_HPP