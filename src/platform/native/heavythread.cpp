#include "heavythread.h"

#if defined(__ANDROID__)
#include "native.h"

#include <cstdio>
#include <cstdlib>
#include <sched.h>
#include <sys/resource.h>
#include <unistd.h>

void NativeHeavyThread(const char* name)
{
    constexpr int DisplayPriority = -8;
    constexpr int MostCores = 32;
    constexpr int LeastBigCores = 4;
    const char* asked = std::getenv("TWIN_BIG_CORES");
    if (asked != nullptr && asked[0] == '0')
    {
        return;
    }

    setpriority(PRIO_PROCESS, static_cast<id_t>(gettid()), DisplayPriority);
    long speeds[MostCores] = {};
    long slowest = 0;
    int count = 0;
    for (; count < MostCores; count++)
    {
        char path[96];
        std::snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", count);
        std::FILE* file = std::fopen(path, "r");
        if (file == nullptr)
        {
            break;
        }

        if (std::fscanf(file, "%ld", &speeds[count]) != 1)
        {
            speeds[count] = 0;
        }

        std::fclose(file);
        if (slowest == 0 || speeds[count] < slowest)
        {
            slowest = speeds[count];
        }
    }

    // (The cores faster than the slowest ones. With too few of them, two on many Mali phones, the threads would share: left alone)
    cpu_set_t cores;
    CPU_ZERO(&cores);
    int big = 0;
    for (int core = 0; core < count; core++)
    {
        if (speeds[core] > slowest)
        {
            CPU_SET(core, &cores);
            big++;
        }
    }

    const bool kept = big >= LeastBigCores && sched_setaffinity(0, sizeof(cores), &cores) == 0;
    Native::Log("threads: %s: priority %d, %s (%d of %d fast)", name, getpriority(PRIO_PROCESS, static_cast<id_t>(gettid())),
                kept ? "on the fast cores" : "on any core", big, count);
}
#else
void NativeHeavyThread(const char*)
{
}
#endif
