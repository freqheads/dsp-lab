# RND overflow flags: manual and original model

This API corrects rounding overflow flags after DSP Lab commit
`f2dfaf0d1e3e127a1c63e468c5fa1ee967c97a35`. Consumer dependency updates require
their own integration checks.

The [DSP56300 Family Manual, Rev. 5](https://www.nxp.com/docs/en/reference-manual/DSP56300FM.pdf)
is the specified source for V and L. The inspected PDF has SHA-256
`b2e8e346fe55b05d20ad0e6bc03d45fd1e080d46d9a9cd9540271c0c37f5a31e`.
Its RND description and condition-code row are on printed pages 13-163/164
(PDF pages 403/404). The V definition is on printed page 5-16 (PDF 96), and
the sticky L definition is on 5-14 (PDF 94). These pages were inspected as
rendered pages as well as extracted text.

RND adds a rounding constant, applies the selected tie rule, and clears the
discarded bits. A positive mathematical rounded result can cross the signed56
maximum while its stored raw56 result wraps to the signed minimum. The manual
requires V to record that overflow and L to become set. Negative rounding does
not underflow signed56: its rounding displacement is nonnegative.

Published f2 and the immutable original interpreter both clear V at that
positive boundary. If incoming L was clear, both also leave it clear. The
historical match is valid evidence about that interpreter and f2; it is not a
hardware flag oracle. The proposal deliberately corrects this behavior while
preserving raw56 data, admitted modes, incoming full SR, C/S and unrelated
bits. A second rounding preserves the already quantized data, clears transient
V, and retains sticky L. Full status is therefore not idempotent after an
overflow, even though the data is idempotent.

The independently retained small cohort contains 432 original instructions
in each optimized and UBSan run: three scaling modes, both RM values, both
accumulators, twelve boundary fixtures and three independent CCR histories.
There are 108 positive wraps, all with the V dispute; 72 also dispute L because
incoming L was clear. Its 216 negative-input controls have no underflow. F2
matches the original data and complete status in every case. Caller PC, peer
accumulator, SP/SC, processing mode and exact instruction retirement are also
checked. These characterization receipts remain immutable.

The proposed API differential keeps the previous original comparator strict.
It independently checks native V/L against the manual rule, then requires
exactly the disputed differences from the original model. Each original cohort
still contains 786,432 instructions and 6,291,456 state checks. It records
58,980 V disputes and 29,622 L disputes, with exact data and all other returned
status bits matching the previous model contract. No fitted values, bit
masking of input SR or comparator tolerance is introduced.

The API represents pure rounding; it does not execute parallel data moves.
The manual's S definition includes an accumulator-to-bus transfer trigger
(3-13 and 5-14), while instruction flag rows include optional parallel moves.
The effect of an authored parallel accumulator transfer must be recovered
separately; preserving S in this pure API does not qualify every instruction's
S behavior. Hardware execution has not been performed. The signed48 ingress
and bounded product sums in a particular consumer can avoid the disputed56
overflow, but that range proof alone does not establish all hardware flags.

The native contract test checks flags, transient V, sticky L, quantization,
input immutability, failure domains, no allocation and `noexcept`. The runnable
example remains unchanged. Physical-hardware qualification and any consumer
integration require separate review.

## Independent vendor simulator

An independent run of the official Motorola DSP56300 simulator, executed banner
`VERSION6.4.4 06-19-2002`, explicitly selected DSP56362. All 288 predeclared cases
verified the complete before-state, instruction readback, unchanged peer and
one-instruction PC advance. The cohort combines both accumulator forms, all
three admitted scaling modes, both RM values, four incoming L/S histories and
six boundary/tie vectors, with incoming C/V set and an independently supplied
peer accumulator.

The corrected helper matches every raw56 result and full SR. The historical
helper matches every result but has 48 V and 24 L disagreements across 48 full
status results; there are no S or other flag differences. Reproduction reparses
all closed unique simulator logs, validates the eight compressed transport
streams and recomputes native predictions from the observed inputs. No stored
prediction substitutes for native execution.

This is an independent vendor model, not physical TI2 measurement. It does not
qualify parallel accumulator transfers, other arithmetic instructions, DM/SM/SA
or reserved scaling modes. Those remain separate contracts. See the
[scoped evidence receipt](validation/rounding-independent-simulator.json).
