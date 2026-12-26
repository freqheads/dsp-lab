#include <dsp_lab/callback_cadence.hpp>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>

static bool watchAllocations = false;
static std::size_t allocations = 0;
void* operator new(std::size_t size) {
    if (watchAllocations) ++allocations;
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using Cadence = dsp_lab::benchmark::CallbackCadence;
using Duration = Cadence::Duration;
using TimePoint = Cadence::TimePoint;
static TimePoint at(Duration::rep ticks) { return TimePoint{Duration{ticks}}; }
static void require(bool value) {
    if (!value) throw std::logic_error("callback cadence contract failed");
}

static void deterministic() {
    for (const auto ticks : {0, -1}) {
        bool rejected = false;
        try { Cadence invalid(Duration{ticks}, at(0)); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected);
    }
    TimePoint current = at(0);
    std::array<TimePoint, 4> targets{};
    std::size_t waits = 0;
    auto now = [&] { return current; };
    auto earlyWait = [&](TimePoint target) {
        targets.at(waits++) = target;
        current += Duration{50};
    };
    Cadence cadence(Duration{10}, at(100));
    watchAllocations = true;
    const auto first = cadence.wait(now, earlyWait);
    require(first.index == 0 && first.scheduled == at(100) && first.actual == at(100));
    require(first.deadline == at(110) && first.lateness == Duration::zero());
    require(waits == 2 && targets[0] == at(100) && targets[1] == at(100));
    // Work was late: keep each old release instead of silently dropping to135.
    current = at(135);
    const auto second = cadence.wait(now, earlyWait);
    const auto third = cadence.wait(now, earlyWait);
    require(second.index == 1 && second.scheduled == at(110) && second.deadline == at(120));
    require(second.actual == at(135) && second.lateness == Duration{25});
    require(third.index == 2 && third.scheduled == at(120) && third.lateness == Duration{15});
    require(waits == 2 && cadence.next_scheduled() == at(130));
    // A planned no-callback pause is explicitly rebased; no fabricated backlog.
    current = at(1000);
    cadence.rebase(current);
    const auto resumed = cadence.wait(now, earlyWait);
    require(resumed.index == 3 && resumed.scheduled == current && resumed.lateness == Duration::zero());
    require(waits == 2 && cadence.period() == Duration{10});
    watchAllocations = false;
    require(allocations == 0);

    // Failed observations/waits must not consume a release. External time can move.
    for (int failure = 0; failure < 3; ++failure) {
        Cadence transactional(Duration{10}, at(100));
        current = at(0);
        int observations = 0;
        bool propagated = false;
        auto throwingNow = [&] {
            ++observations;
            if ((failure == 0 && observations == 1) ||
                (failure == 2 && observations == 2)) throw std::runtime_error("clock failure");
            return current;
        };
        auto throwingWait = [&](TimePoint target) {
            current = target;
            if (failure == 1) throw std::runtime_error("wait failure");
        };
        try { transactional.wait(throwingNow, throwingWait); }
        catch (const std::runtime_error&) { propagated = true; }
        require(propagated && transactional.next_index() == 0 && transactional.next_scheduled() == at(100));
        const auto retried = transactional.wait(now, [&](TimePoint target) { current = target; });
        require(retried.index == 0 && retried.scheduled == at(100));
    }
    bool rejected = false;
    try { Cadence overflow(Duration{1}, TimePoint::max()); }
    catch (const std::overflow_error&) { rejected = true; }
    require(rejected);
    Cadence bounded(Duration{1}, at(0));
    rejected = false;
    try { bounded.rebase(TimePoint::max()); }
    catch (const std::overflow_error&) { rejected = true; }
    require(rejected && bounded.next_scheduled() == at(0) && bounded.next_index() == 0);
    // Representable last deadline; next wait must fail before invoking closures.
    Cadence exhausted(Duration::max(), at(0));
    current = at(0);
    exhausted.wait(now, earlyWait);
    int called = 0;
    rejected = false;
    try { exhausted.wait([&] { ++called; return current; }, [&](TimePoint) { ++called; }); }
    catch (const std::overflow_error&) { rejected = true; }
    require(rejected && called == 0 && exhausted.next_index() == 1);
    // Extreme injected epochs must not overflow lateness subtraction.
    Cadence wide(Duration{1}, TimePoint::min());
    rejected = false;
    try { wide.wait([] { return TimePoint::max(); }, [](TimePoint) {}); }
    catch (const std::overflow_error&) { rejected = true; }
    require(rejected && wide.next_index() == 0 && wide.next_scheduled() == TimePoint::min());
    // Largest representable lateness is accepted exactly.
    Cadence edge(Duration{1}, at(-1));
    const auto last = edge.wait([] { return TimePoint::max() - Duration{1}; }, [](TimePoint) {});
    require(last.lateness == Duration::max());
    std::cout << "callback cadence deterministic contracts passed\n";
}

static void wallSmoke() {
    // Correctness only: no jitter/performance upper bound under current load.
    using namespace std::chrono;
    const auto period = duration_cast<Duration>(milliseconds{5});
    const auto firstTarget = Cadence::Clock::now() + duration_cast<Duration>(milliseconds{2});
    Cadence cadence(period, firstTarget);
    for (std::uint64_t i = 0; i < 3; ++i) {
        const auto release = cadence.wait();
        require(release.index == i && release.scheduled == firstTarget + Duration::rep(i) * period);
        require(release.actual >= release.scheduled && release.lateness == release.actual - release.scheduled);
        require(release.deadline == release.scheduled + period);
    }
    require(Cadence::Clock::now() >= firstTarget + 2 * period);
    std::cout << "callback cadence wall-clock correctness smoke passed\n";
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--wall-smoke") wallSmoke();
    else deterministic();
}
