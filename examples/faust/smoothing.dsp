// Delta-form smoothing; coefficient is unitless, updated between blocks.
a = hslider("coefficient", 0.01, 0, 1, 0.001);
process = (\(previous, input).(previous + a*(input-previous))) ~ _;
