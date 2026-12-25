// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_period_hints.hpp>
#include <cmath>
#include <cstdio>
#include <vector>

int main() {
    namespace rt = dsp_lab::runtime;
    rt::CrossingPeriodConfig config;
    config.sampleRate = 44100.;
    config.maxComparisonPairs = std::size_t(std::ceil(config.sampleRate / config.minHz));
    rt::CrossingPeriodHints hints;
    // All allocation occurs during setup; the helper retains no scratch view.
    std::vector<rt::CrossingVerificationPair> pairs(config.maxComparisonPairs);
    hints.prepare(config);
    const rt::CrossingVerificationScratch scratch{pairs.data(), pairs.size()};
    for (int n = 0; n < 2400; ++n)
        hints.pushWithVerificationScratch(.2 * std::sin(6.283185307179586 * 800. * n / config.sampleRate), scratch);
    const auto& result = hints.result();
    std::printf("{\"samples\":%llu,\"candidates\":%zu,\"scratch_pairs\":%zu,\"ready\":%s}\n",
        static_cast<unsigned long long>(result.samplesSeen), result.candidateCount, pairs.size(),
        result.candidateCount && result.candidates[0].waveformReady ? "true" : "false");
    return result.candidateCount && result.candidates[0].waveformReady ? 0 : 1;
}
