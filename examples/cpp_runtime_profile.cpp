#include <dsp_lab/runtime_profile.hpp>
#include <memory>
int main(int argc, char** argv) {
    if (argc != 2) return 1; // caller-owned output directory
    using Session = dsp_lab::profile::Session<2, 1, 64>;
    auto p = std::make_unique<Session>();
    Session::Config c; c.directory = argv[1]; c.buildTag = "example";
    c.contextNames = {{"audio", "service"}}; c.settingNames = {{"gain"}};
    c.serviceContext = 1; p->configure(c); // worker
    { auto a = p->audio(128, 48000); a.context(0, {{1.}});
      a.beginCore(); /* owned DSP */ a.endCore(); } // audio actor
    p->finish(); // after audio actor stops
}
