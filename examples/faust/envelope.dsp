// Input is already rectified. Caller owns detector and control cadence.
attack = hslider("attack", 0.1, 0, 1, 0.001);
release = hslider("release", 0.001, 0, 1, 0.001);
step(previous, input) = previous + (input-previous)*rate
with { rate = select2(input > previous, release, attack); };
process = step ~ _;
