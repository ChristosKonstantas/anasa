#include "RaceCheck.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include "EngineStress.hpp"
#include "ExecutorStress.hpp"
#include "SpscQueueStress.hpp"
#include "WakeSignalStress.hpp"
#include "Watchdog.hpp"

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define ANASA_RACE_CHECK_TSAN 1
#endif
#if __has_feature(address_sanitizer)
#define ANASA_RACE_CHECK_ASAN 1
#endif
#endif

#if defined(__SANITIZE_THREAD__)
#define ANASA_RACE_CHECK_TSAN 1
#endif

#if defined(__SANITIZE_ADDRESS__)
#define ANASA_RACE_CHECK_ASAN 1
#endif

namespace anasa
{
    RaceCheck::RaceCheck()
        : _settings(),
          _only(),
          _scenarios()
    {
        // Ordered from the smallest primitive to the full pipeline, so the first failure points at the lowest layer.
        _scenarios.push_back(std::make_unique<SpscQueueStress>());
        _scenarios.push_back(std::make_unique<WakeSignalStress>());
        _scenarios.push_back(std::make_unique<ExecutorStress>());
        _scenarios.push_back(std::make_unique<EngineStress>());
    }

    int RaceCheck::run(int argc, char** argv)
    {
        try
        {
            configure(argc, argv);
        }
        catch (const std::invalid_argument& exception)
        {
            std::cerr << "race-check: " << exception.what() << "\n\n";
            printUsage();
            return 2;
        }

        std::cout << "anasa race-check\n"
                  << "  sanitizer : " << sanitizerName() << '\n'
                  << "  rounds    : " << _settings.rounds << '\n'
                  << "  seed      : " << _settings.seed << '\n'
                  << "  duration  : " << _settings.durationMilliseconds << " ms per Executor/Engine round\n"
                  << "  hardware  : " << std::thread::hardware_concurrency() << " threads\n";

#if !defined(ANASA_RACE_CHECK_TSAN) && !defined(ANASA_RACE_CHECK_ASAN)
        std::cout << "  NOTE: no sanitizer detected. Only functional checks run; data races are not reported.\n";
#endif

        std::cout << '\n';

        int failedScenarios = 0;
        int executedScenarios = 0;

        for (const std::unique_ptr<IStressScenario>& scenario : _scenarios)
        {
            if (!isSelected(*scenario))
                continue;

            ++executedScenarios;

            if (!runScenario(*scenario))
                ++failedScenarios;
        }

        if (executedScenarios == 0)
        {
            std::cerr << "race-check: --only matched no scenario\n";
            return 2;
        }

        std::cout << '\n' << (failedScenarios == 0 ? "race-check: all checks passed" : "race-check: FAILED") << '\n';

#if defined(ANASA_RACE_CHECK_TSAN)
        std::cout << "Any ThreadSanitizer report is printed above and makes the process exit with code 66.\n";
#endif

        return failedScenarios == 0 ? 0 : 1;
    }

    void RaceCheck::printUsage()
    {
        std::cout <<
            "Usage: race-check [options]\n"
            "\n"
            "Stress-tests the concurrent parts of anasa. Build it with a sanitizer\n"
            "(-DANASA_SANITIZER=thread or address-undefined) so data races and memory\n"
            "errors are reported by the sanitizer runtime.\n"
            "\n"
            "Options:\n"
            "  --quick               Short run for CI (1 round, 400 ms storms, fewer items).\n"
            "  --rounds N            Repetitions of each scenario (default 3).\n"
            "  --seed N              Base random seed (default 12345).\n"
            "  --duration-ms N       Storm length per Executor/Engine round (default 1500).\n"
            "  --timeout-ms N        Liveness limit before reporting a lost wake-up (default 30000).\n"
            "  --workers N           Executor worker threads (default 4).\n"
            "  --only NAME[,NAME]    Run only these scenarios: spsc, wake, executor, engine.\n"
            "  --help                Show this text.\n";
    }

    const char* RaceCheck::sanitizerName()
    {
#if defined(ANASA_RACE_CHECK_TSAN)
        return "ThreadSanitizer";
#elif defined(ANASA_RACE_CHECK_ASAN)
        return "AddressSanitizer (+UBSan if enabled at build time)";
#else
        return "none";
#endif
    }

    int RaceCheck::parseInteger(std::string_view text, int minimum, int maximum)
    {
        int value = 0;
        const char* const end = text.data() + text.size();
        const std::from_chars_result parsed = std::from_chars(text.data(), end, value);

        if (parsed.ec != std::errc() || parsed.ptr != end || value < minimum || value > maximum)
        {
            throw std::invalid_argument("Expected an integer in [" + std::to_string(minimum) + ", " + std::to_string(maximum) +
                                        "], got '" + std::string(text) + "'");
        }

        return value;
    }

    void RaceCheck::configure(int argc, char** argv)
    {
        for (int index = 1; index < argc; ++index)
        {
            const std::string_view argument(argv[index]);

            const auto nextValue = [&]() -> std::string_view
            {
                if (index + 1 >= argc)
                    throw std::invalid_argument("Missing value after " + std::string(argument));

                return std::string_view(argv[++index]);
            };

            if (argument == "--help")
            {
                printUsage();
                std::exit(0);
            }
            else if (argument == "--quick")
                applyQuickProfile();
            else if (argument == "--rounds")
                _settings.rounds = parseInteger(nextValue(), 1, 1000);
            else if (argument == "--seed")
                _settings.seed = static_cast<unsigned>(parseInteger(nextValue(), 0, 2147483647));
            else if (argument == "--duration-ms")
                _settings.durationMilliseconds = parseInteger(nextValue(), 10, 3600000);
            else if (argument == "--timeout-ms")
                _settings.timeoutMilliseconds = parseInteger(nextValue(), 100, 3600000);
            else if (argument == "--workers")
                _settings.workerCount = parseInteger(nextValue(), 1, 64);
            else if (argument == "--only")
            {
                const std::string_view list = nextValue();
                std::size_t start = 0;

                while (start <= list.size())
                {
                    const std::size_t comma = std::min(list.find(',', start), list.size());

                    if (comma > start)
                        _only.emplace_back(list.substr(start, comma - start));

                    start = comma + 1;
                }
            }
            else
                throw std::invalid_argument("Unknown option '" + std::string(argument) + "'");
        }
    }

    void RaceCheck::applyQuickProfile()
    {
        _settings.rounds = 1;
        _settings.durationMilliseconds = 400;
        _settings.queueItems = 50000;
        _settings.wakeItemsPerProducer = 5000;
    }

    bool RaceCheck::isSelected(const IStressScenario& scenario) const
    {
        if (_only.empty())
            return true;

        return std::find(_only.begin(), _only.end(), scenario.name()) != _only.end();
    }

    bool RaceCheck::runScenario(IStressScenario& scenario)
    {
        std::cout << "[" << scenario.name() << "] " << scenario.description() << std::endl;

        bool passed = true;

        for (int round = 0; round < _settings.rounds; ++round)
        {
            StressResult result;

            // Generous: the scenarios report stalls themselves after timeoutMilliseconds. This only catches threads that cannot be released.
            const std::chrono::milliseconds limit(static_cast<long long>(_settings.durationMilliseconds) + 3LL * _settings.timeoutMilliseconds + 10000LL);
            Watchdog watchdog(std::string(scenario.name()) + " round " + std::to_string(round), limit);

            try
            {
                result = scenario.run(_settings, round);
            }
            catch (const std::exception& exception)
            {
                result.passed = false;
                result.failure = std::string("Unexpected exception: ") + exception.what();
            }

            watchdog.disarm();
            printResult(scenario, round, result);

            if (!result.passed)
            {
                passed = false;
                break; // Later rounds add noise once the first failure is known.
            }
        }

        return passed;
    }

    void RaceCheck::printResult(const IStressScenario& scenario, int round, const StressResult& result)
    {
        std::cout << "  " << std::left << std::setw(9) << scenario.name()
                  << " round " << round
                  << "  " << (result.passed ? "ok  " : "FAIL")
                  << "  ops=" << result.operations
                  << "  " << std::fixed << std::setprecision(0) << result.milliseconds << " ms" << '\n';

        if (!result.passed)
            std::cout << "    -> " << result.failure << '\n';

        std::cout.flush();
    }

} // namespace anasa