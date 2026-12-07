#ifndef RACE_CHECK_SETTINGS_HPP
#define RACE_CHECK_SETTINGS_HPP

namespace anasa
{
    struct RaceCheckSettings
    {
        int      rounds                = 3;      // Repetitions of every scenario. Each round uses a different seed.
        unsigned seed                  = 12345;  // Base seed. Round r uses seed + r.
        int      durationMilliseconds  = 1500;   // Command storm / start-stop storm length per Executor and Engine round.
        int      timeoutMilliseconds   = 30000;  // Liveness limit. Exceeding it is reported as a lost wake-up or a hang.

        int      queueItems            = 200000; // Blocks pushed through the SPSC queue per round.
        int      wakeProducers         = 4;      // Producer threads notifying one WakeSignal.
        int      wakeItemsPerProducer  = 20000;  // Items published by each WakeSignal producer per round.

        int      workerCount           = 4;      // Executor workers in the Executor and Engine scenarios.
        int      workIterations        = 20;     // Synthetic render cost. Kept small: sanitizers slow rendering 5-20x.
    };

} // namespace anasa

#endif // RACE_CHECK_SETTINGS_HPP