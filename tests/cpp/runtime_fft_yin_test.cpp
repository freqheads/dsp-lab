// SPDX-License-Identifier: MIT
// Experimental native contracts; these are not consumer acceptance gates.
#include <dsp_lab/runtime_fft_yin.hpp>
#include <dsp_lab/runtime_compensated_sum.hpp>
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <array>
#include <cfenv>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace rt = dsp_lab::runtime;
namespace p = rt::experimental;
using Sum = p::DoubleNeumaierSum;
using SmallTracker = p::FftYinTracker<64, 64, 32, Sum>;
using TargetTracker = p::FftYinTracker<2048, 1383, 679, Sum>;
using PublishedReference = rt::NeumaierRollingYin<rt::RollingYinBackend::scalar, rt::RollingYinLagUpdate::eager>;
static unsigned checks = 0, failures = 0;
static void check(bool okay, const char* control) {
    ++checks; if (!okay) { ++failures; std::printf("FAIL %s\n", control); }
}
static bool sameBits(double left, double right) {
    std::uint64_t a = 0, b = 0;
    std::memcpy(&a, &left, sizeof(a)); std::memcpy(&b, &right, sizeof(b)); return a == b;
}
static rt::RollingYinConfig smallConfig() {
    rt::RollingYinConfig c; c.sampleRate = 64.; c.minHz = 4.; c.maxHz = 16.;
    c.windowSamples = 16; c.estimateCadence = 4; c.threshold = .15; c.silenceRms = 1.e-5;
    return c;
}
static p::FftYinOptions smallOptions() {
    p::FftYinOptions options;
    options.curve.window = 16; options.curve.lastLag = 17; options.curve.fftSize = 64;
    options.curve.queryCadence = 4; options.curve.inputMagnitudeBound = 16.;
    options.curve.pairedMagnitudeRatio = 1.e8;
    options.curve.pairDecline = p::FftYinPairDeclineAction::independentTransforms;
    options.curve.nearZeroAbsolute = 1.e-8; // Diagnostic fallback trigger, not consumer threshold.
    options.curve.literalPolicy = p::FftYinLiteralPolicy::allLagsOnAmbiguity;
    options.curve.literalPairBudget = 16 * 17;
    options.uncertified = p::FftYinUncertifiedCurveUse::diagnosticOptIn; return options;
}

static void independentResolverControls() {
    rt::RollingYinConfig c; c.sampleRate = 16.; c.minHz = 4.; c.maxHz = 8.;
    c.windowSamples = 4; c.threshold = .15; c.silenceRms = .1;
    std::array<double, 6> raw{{0.,1.,.4,.02,.03,.5}}, normalized{};
    rt::RollingYinResult r; r.ready = true; r.samplesSeen = 999;
    auto status = p::resolveYinCurve<Sum>(c, 2, 4, raw.data(), raw.size(), normalized.data(), normalized.size(), 4., r);
    check(status == p::YinCurveResolverStatus::voiced && r.voiced && r.updated && r.estimateSample == 999, "generic resolver publishes a real voiced query");
    long double cumulative = 0.L;
    for (std::size_t lag = 1; lag <= 5; ++lag) {
        cumulative += static_cast<long double>(raw[lag]);
        const long double expected = static_cast<long double>(raw[lag]) * lag / cumulative;
        check(std::abs(static_cast<long double>(normalized[lag]) - expected) <= 8.L * std::numeric_limits<double>::epsilon(), "independent full-prefix normalization diagnostic");
    }
    const long double a = 4.L/7.L, b = 3.L/71.L, d = 12.L/145.L;
    const long double period = 3.L + .5L * (a-d) / (a-2.L*b+d);
    check(std::abs(static_cast<long double>(r.periodSamples)-period) <= 16.L * std::numeric_limits<double>::epsilon(), "first-trough interpolation independently derived");
    check(std::lround(r.periodSamples) == 3 && r.rms == 1., "voicing is not a default-zero or wrong-octave success");
    for (const std::size_t badLag : {std::size_t(1),std::size_t(5)}) {
        const double saved = raw[badLag]; raw[badLag] = -.01;
        r.ready = true; r.samplesSeen = 1000 + badLag;
        status = p::resolveYinCurve<Sum>(c, 2, 4, raw.data(), raw.size(), normalized.data(), normalized.size(), 4., r);
        check(status == p::YinCurveResolverStatus::numericalRejected && !r.voiced && r.frequencyHz == 0., "fftYinNegative prefix/interpolation support rejects complete curve");
        for (double value : normalized) check(std::isnan(value), "fftYinNegative curve fully invalidated without clamp");
        check(raw[badLag] == -.01, "resolver preserves raw fftYinNegative evidence"); raw[badLag] = saved;
    }
    status = p::resolveYinCurve<Sum>(c, 2, 4, raw.data(), raw.size(), normalized.data(), normalized.size(), 0., r);
    check(status == p::YinCurveResolverStatus::silent && !r.voiced && std::isfinite(normalized[3]), "silent RMS still computes full normalized curve");
    status = p::resolveYinCurve<Sum>(c, 2, 4, raw.data(), raw.size()-1, normalized.data(), normalized.size(), 4., r);
    check(status == p::YinCurveResolverStatus::invalidArguments && !r.voiced, "missing maxLag+1 support rejected");
    check(!r.updated && r.estimateSample == 0, "invalid resolver call clears stale query timing");
    r.ready = false; r.updated = true; r.estimateSample = 123;
    status = p::resolveYinCurve<Sum>(c, 2, 4, raw.data(), raw.size(), normalized.data(), normalized.size(), 4., r);
    check(status == p::YinCurveResolverStatus::notReady && !r.updated && r.estimateSample == 0, "not-ready reused result clears old query timing");
    r.ready = true;
    raw[3] = std::numeric_limits<double>::quiet_NaN();
    status = p::resolveYinCurve<Sum>(c, 2, 4, raw.data(), raw.size(), normalized.data(), normalized.size(), 4., r);
    check(status == p::YinCurveResolverStatus::numericalRejected && std::isnan(normalized[0]), "fftYinNonfinite raw curve invalidates sentinel");
}

static void finitePublishedTraceProposal() {
    // Planned finite extraction/energy trace proof, not a claimed result.
    // Dyadic period8 source gives exact positive pair squares; compare against
    // the ACTUAL published reference, not another copy of private estimate().
    auto tracker = std::make_unique<SmallTracker>(smallOptions()); tracker->prepare(smallConfig());
    auto reference = std::make_unique<PublishedReference>(); reference->prepare(smallConfig());
    const std::array<double,8> waveform{{0.,.5,1.,.5,0.,-.5,-1.,-.5}};
    bool sawVoiced = false;
    for (std::size_t i = 0; i < 160; ++i) {
        const auto observed = tracker->push(waveform[i%8]), expected = reference->push(waveform[i%8]);
        check(observed.ready == expected.ready && observed.updated == expected.updated && observed.samplesSeen == expected.samplesSeen, "published readiness/cadence/public clock trace");
        if (!observed.updated) continue;
        check(observed.estimateSample == expected.estimateSample && observed.voiced == expected.voiced, "published query timestamps and voicing trace");
        check(sameBits(observed.rms, expected.rms), "original uncentered rolling RMS trace exact");
        check(sameBits(observed.frequencyHz, expected.frequencyHz) && sameBits(observed.periodSamples, expected.periodSamples) && sameBits(observed.confidence, expected.confidence), "generic first-threshold selector field trace exact");
        for (std::size_t lag = 0; lag <= 17; ++lag)
            check(sameBits(tracker->normalizedDifferenceAtLag(lag), reference->normalizedDifferenceAtLag(lag)), "full normalized curve trace including below-search prefix and +1");
        if (observed.voiced) { sawVoiced = true; check(std::lround(observed.periodSamples) == 8, "known independent period8 is actually selected"); }
    }
    check(sawVoiced, "a tracker that skips all shifting evidence cannot pass nominal control");
}

static void unavailableDoesNotReuseVoicing() {
    auto options = smallOptions(); options.curve.pairedMagnitudeRatio = 1.;
    options.curve.pairDecline = p::FftYinPairDeclineAction::declineCurve;
    auto tracker = std::make_unique<SmallTracker>(options); tracker->prepare(smallConfig());
    const std::array<double,8> waveform{{0.,.5,1.,.5,0.,-.5,-1.,-.5}};
    bool voicedBefore = false, declinedAfter = false;
    for (std::size_t i = 0; i < 120 + 24; ++i) {
        const auto value = i < 120 ? waveform[i%8] : (i%2 ? 1.e-8 : -1.e-8);
        const auto r = tracker->push(value);
        if (i < 120 && r.voiced) voicedBefore = true;
        if (r.updated && tracker->rawObservation().status == p::FftYinCurveStatus::pairedDomainDeclined) {
            declinedAfter = true;
            check(r.ready && !r.voiced && r.frequencyHz == 0. && r.periodSamples == 0. && r.confidence == 0., "unavailable query clears previous voiced evidence");
            check(r.estimateSample == tracker->rawObservation().query.sample, "unavailable query still publishes original clock");
            check(tracker->diagnostics().resolution == p::YinCurveResolverStatus::unavailable, "unavailable diagnostic never retains old voiced-success status");
            for (std::size_t lag = 0; lag <= 17; ++lag)
                check(std::isnan(tracker->normalizedDifferenceAtLag(lag)), "unavailable query invalidates entire normalized curve");
        }
    }
    check(voicedBefore && declinedAfter, "unavailable-after-voiced fftYinNegative control actually exercised");
    options.uncertified = p::FftYinUncertifiedCurveUse::holdUnavailable;
    auto held = std::make_unique<SmallTracker>(options); held->prepare(smallConfig());
    bool heldQuery = false;
    for (std::size_t i = 0; i < 40; ++i) {
        const auto r = held->push(waveform[i%8]);
        if (r.updated) { heldQuery = true; check(r.ready && !r.voiced && std::isnan(held->normalizedDifferenceAtLag(0)), "uncertified default cannot masquerade as nominal pitch pass"); }
    }
    check(heldQuery, "held control still performs original query clock");
}

static void targetPublicGeometry() {
    rt::RollingYinConfig c; c.sampleRate = 44100.; c.minHz = 65.; c.maxHz = 1000.;
    c.windowSamples = 704; c.estimateCadence = 29; c.threshold = .15; c.silenceRms = 1.e-5;
    p::FftYinOptions o; o.curve.window = 704; o.curve.lastLag = 679; o.curve.fftSize = 2048;
    o.curve.queryCadence = 29; o.curve.inputMagnitudeBound = 16.; o.curve.pairedMagnitudeRatio = 1.e8;
    o.curve.pairDecline = p::FftYinPairDeclineAction::independentTransforms;
    auto tracker = std::make_unique<TargetTracker>(o); tracker->prepare(c);
    check(tracker->prepared() && tracker->minimumLag() == 45 && tracker->maximumLag() == 678 && tracker->requiredHistorySamples() == 1383, "actual target public geometry");
    std::vector<std::uint64_t> queries;
    for (std::size_t i = 0; i < 1412; ++i) {
        const auto r = tracker->push(.01*double((17*i)%53)-.26);
        if (r.updated) queries.push_back(r.estimateSample);
        check(r.ready == (i+1>=1383), "target readiness does not shrink to FFT hop");
    }
    check(queries == std::vector<std::uint64_t>({1383,1412}), "actual target original29-sample query chronology");
    tracker->reset(); check(!tracker->ready() && tracker->result().samplesSeen == 0 && tracker->prepared(), "public reset discards all evidence but keeps preparation");
}

static void collectorBudgetAndInputControls() {
    const std::array<double,8> waveform{{0.,.5,1.,.5,0.,-.5,-1.,-.5}};
    auto limitedOptions = smallOptions(); limitedOptions.curve.nearZeroAbsolute = 1.e6;
    limitedOptions.curve.literalPairBudget = 16 * 17 - 1;
    auto limited = std::make_unique<SmallTracker>(limitedOptions); limited->prepare(smallConfig());
    for (std::size_t i = 0; i < 33; ++i) limited->push(waveform[i%8]);
    const auto& raw = limited->rawObservation();
    check(raw.status == p::FftYinCurveStatus::literalBudgetDeclined && raw.query.work.literalPairs == 0 && raw.query.work.literalBudgetDeclines == 1, "collector retains whole-budget decline without partial work");
    check(limited->result().ready && limited->result().updated && !limited->result().voiced && limited->result().estimateSample == 33, "budget unavailable retains readiness/query stamp but no pitch");
    check(limited->diagnostics().state == p::FftYinTrackerCurveState::rawAmbiguous && std::isnan(limited->normalizedDifferenceAtLag(0)), "budget ambiguity invalidates normalized sentinel");
    check((limited->lastQueryFlags(1) & p::fftYinNearZeroDiagnostic) && sameBits(limited->lastQueryFftDifference(1), limited->lastQueryDifference(1)), "collector forwards unrepaired FFT value/flags");
    auto tracker = std::make_unique<SmallTracker>(smallOptions()); tracker->prepare(smallConfig());
    for (std::size_t i = 0; i < 64; ++i) tracker->push(waveform[i%8]);
    check(tracker->result().voiced, "invalid-after-voiced precondition actually voiced");
    const auto invalid = tracker->push(std::numeric_limits<double>::quiet_NaN());
    check(!invalid.ready && !invalid.updated && !invalid.voiced && invalid.samplesSeen == 0 && invalid.estimateSample == 0 && tracker->diagnostics().inputRejected, "invalid-after-voiced resets all clocks/evidence");
    for (std::size_t i = 0; i < 32; ++i) check(!tracker->push(waveform[i%8]).ready, "invalid reset requires complete new written history");
    check(tracker->push(waveform[0]).ready && tracker->result().estimateSample == 33, "invalid reset restores original first query");
    const auto outside = tracker->push(17.);
    check(!outside.ready && outside.samplesSeen == 0 && tracker->diagnostics().inputRejected, "explicit input-bound rejection resets collector too");
}

static void actualRateKnownPeriodAndWrongSkippedControls() {
    rt::RollingYinConfig c; c.sampleRate = 44100.; c.minHz = 65.; c.maxHz = 1000.;
    c.windowSamples = 704; c.estimateCadence = 29; c.threshold = .15; c.silenceRms = 1.e-5;
    p::FftYinOptions o; o.curve.window = 704; o.curve.lastLag = 679; o.curve.fftSize = 2048;
    o.curve.queryCadence = 29; o.curve.inputMagnitudeBound = 16.; o.curve.pairedMagnitudeRatio = 1.e8;
    o.curve.pairDecline = p::FftYinPairDeclineAction::independentTransforms;
    o.curve.nearZeroAbsolute = 1.e-8; o.curve.literalPolicy = p::FftYinLiteralPolicy::allLagsOnAmbiguity;
    o.curve.literalPairBudget = 704 * 679; o.uncertified = p::FftYinUncertifiedCurveUse::diagnosticOptIn;
    auto tracker = std::make_unique<TargetTracker>(o); tracker->prepare(c);
    auto reference = std::make_unique<PublishedReference>(); reference->prepare(c);
    const auto nominal = [](const rt::RollingYinResult& r) { return r.voiced && std::lround(r.periodSamples) == 200; };
    unsigned publications = 0;
    for (std::size_t i = 0; i < 1412; ++i) {
        const auto phase = i % 200;
        const double sample = (phase < 100 ? double(phase)-50. : 150.-double(phase))/64.;
        const auto observed = tracker->push(sample), original = reference->push(sample);
        check(observed.ready == original.ready && observed.updated == original.updated && observed.samplesSeen == original.samplesSeen, "actual-rate known-F0 public clock trace");
        if (!observed.updated) continue;
        ++publications;
        check(nominal(observed) && nominal(original), "actual44.1k independently known220.5Hz evidence is voiced/correct");
        check(sameBits(observed.rms, original.rms), "actual-rate dyadic uncentered RMS collector trace exact");
        check(observed.estimateSample == original.estimateSample, "actual known-F0 query timestamp exact");
        check(tracker->rawObservation().query.work.literalPairs <= 704*679, "actual-rate literal cap retained");
    }
    check(publications == 2, "known-F0 control cannot pass by skipping all queries");
    auto wrong = tracker->result(); wrong.periodSamples = 400.;
    check(!nominal(wrong), "wrong-octave fftYinNegative control rejected by independent-period check");
    auto skipped = tracker->result(); skipped.voiced = false; skipped.frequencyHz = 0.;
    check(!nominal(skipped), "skipped-evidence fftYinNegative control rejected");
}

static void setupHelperAndUnavailableRms() {
    using Large = p::FftYinTracker<8192,8192,4096>;
    const std::array<double,5> rates{{8000.,44100.,48000.,96000.,192000.}};
    const std::array<std::size_t,5> windows{{128,704,768,1504,2976}};
    const std::array<std::size_t,5> lags{{124,679,739,1477,2954}};
    const std::array<std::size_t,5> histories{{252,1383,1507,2981,5930}};
    const std::array<std::size_t,5> sizes{{256,2048,2048,4096,8192}};
    const std::array<std::size_t,5> cadences{{5,29,32,64,128}};
    auto base = smallOptions(); base.curve.inputMagnitudeBound = 1024.;
    base.curve.centering = p::FftYinCentering::newestSample;
    base.curve.literalPairBudget = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t i=0;i<rates.size();++i) {
        rt::RollingYinConfig config; config.sampleRate=rates[i];config.minHz=65.;config.maxHz=1000.;
        config.windowSamples=windows[i];config.estimateCadence=cadences[i];
        p::FftYinOptions derived;
        check(p::configureFftYinOptions<8192,8192,4096>(config,base,derived), "generic helper supports declared multi-rate capacities");
        check(derived.curve.window==windows[i] && derived.curve.lastLag==lags[i] && derived.curve.fftSize==sizes[i] && derived.curve.queryCadence==cadences[i], "setup derives full support and minimum sufficient FFT");
        check(derived.curve.literalPairBudget==base.curve.literalPairBudget && derived.curve.centering==base.curve.centering, "caller policy and full uint64 budget preserved");
        auto tracker=std::make_unique<Large>(derived);tracker->prepare(config);
        check(tracker->requiredHistorySamples()==histories[i] && tracker->options().curve.fftSize==sizes[i], "configured tracker exposes actual geometry receipt");
        unsigned char saved[sizeof(derived)];std::memcpy(saved,&derived,sizeof(derived));
        auto invalid=config;invalid.windowSamples=8192;
        check(!p::configureFftYinOptions<8192,8192,4096>(invalid,base,derived) && std::memcmp(saved,&derived,sizeof(derived))==0, "unsupported setup preserves complete output bytes");
        check(p::configureFftYinOptions<8192,8192,4096>(config,derived,derived), "setup supports base/output alias transaction");
        auto badPolicy=base;badPolicy.curve.pairedMagnitudeRatio=.5;
        check(!p::configureFftYinOptions<8192,8192,4096>(config,badPolicy,derived), "invalid paired policy rejected in setup");
    }
    p::DoubleNeumaierSum sum;sum.add(1.e16);sum.add(1.);sum.add(-1.e16);
    check(sum.value()==1., "public compensated sum retains cancelled unit");sum.clear();check(sum.value()==0., "public sum clear");
    const std::array<double,8> waveform{{0.,.5,1.,.5,0.,-.5,-1.,-.5}};
    for (bool held : {false,true}) {
        auto options=smallOptions();
        if(held)options.uncertified=p::FftYinUncertifiedCurveUse::holdUnavailable;
        else {options.curve.nearZeroAbsolute=1.e6;options.curve.literalPairBudget=16*17-1;}
        auto tracker=std::make_unique<SmallTracker>(options);tracker->prepare(smallConfig());
        for(std::size_t i=0;i<33;++i)tracker->push(waveform[i%8]);
        const auto& r=tracker->result();
        check(tracker->rawObservation().query.computed && r.ready && r.updated && !r.voiced, "RMS regression exercises computed unavailable/held query");
        check(r.rms==std::sqrt(.375) && r.rms>0., "unavailable query retains valid original uncentered rolling RMS");
        check(r.frequencyHz==0. && r.confidence==0. && std::isnan(tracker->normalizedDifferenceAtLag(0)), "nonzero RMS does not revive unavailable pitch or curve");
    }
}

static void runTrackerFixture() {
    independentResolverControls(); finitePublishedTraceProposal(); unavailableDoesNotReuseVoicing(); targetPublicGeometry();
    collectorBudgetAndInputControls(); actualRateKnownPeriodAndWrongSkippedControls();
    setupHelperAndUnavailableRms();
    std::printf("{\"scope\":\"experimental-tracker-fixture\",\"checks\":%u,\"failures\":%u}\n", checks, failures);
}

int main() {
    const int oldRound = std::fegetround(), oldExceptions = std::fetestexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
    std::uint64_t oldFpcr = 0, oldFpsr = 0;
    __asm__ volatile("mrs %0,fpcr" : "=r"(oldFpcr)); __asm__ volatile("mrs %0,fpsr" : "=r"(oldFpsr));
    constexpr int scopes = 2;
#else
    constexpr int scopes = 1;
#endif
    for (int fz = 0; fz < scopes; ++fz) {
        std::fenv_t saved{}; check(std::feholdexcept(&saved) == 0, "save/mask FP environment");
        check(std::fesetround(FE_TONEAREST) == 0, "select explicit RNE");
#if defined(__aarch64__)
        std::uint64_t selected = 0; __asm__ volatile("mrs %0,fpcr" : "=r"(selected));
        selected &= ~((std::uint64_t(3)<<22)|(std::uint64_t(31)<<8)|(std::uint64_t(1)<<15)|(std::uint64_t(1)<<24));
        selected |= std::uint64_t(fz)<<24;
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(selected) : "memory");
        std::uint64_t actual = 0; __asm__ volatile("mrs %0,fpcr" : "=r"(actual));
        check(actual == selected, "FZ/trap mask readback");
#endif
        const auto before = checks, failedBefore = failures;
        runTrackerFixture();
        check(std::fegetround() == FE_TONEAREST, "processing preserves RNE");
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr" : "=r"(actual)); check(actual == selected, "processing preserves selected FPCR");
#endif
        std::printf("{\"scope\":\"RNE\",\"fz\":%d,\"checks\":%u,\"failures\":%u}\n",fz,checks-before,failures-failedBefore);
        std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(oldFpcr) : "memory");
        __asm__ volatile("msr fpsr,%0" :: "r"(oldFpsr) : "memory");
        std::uint64_t fpcr = 0, fpsr = 0;
        __asm__ volatile("mrs %0,fpcr" : "=r"(fpcr)); __asm__ volatile("mrs %0,fpsr" : "=r"(fpsr));
        check(fpcr == oldFpcr && fpsr == oldFpsr, "FPCR/FPSR restored");
#endif
        check(std::fegetround() == oldRound && std::fetestexcept(FE_ALL_EXCEPT) == oldExceptions, "standard environment restored");
    }
    std::printf("{\"scope\":\"tracker-arithmetic-not-consumer-admission\",\"fp_scopes\":%d,\"checks\":%u,\"failures\":%u}\n",scopes,checks,failures);
    return failures ? 1 : 0;
}
