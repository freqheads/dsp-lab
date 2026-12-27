# Changes

## 1.2.0.dev36

- Avoid blocked-YIN lag work only after proving the complete physical history
  contains exact zeros; retain ordinary sample/readiness/estimate clocks.
- Add explicit fixed-rounded-interval and nominal-request estimate grids for
  blocked YIN. These optional modes change publication timing and require
  separate complete-consumer sound and response qualification.
- Reuse the maintained fixed-capacity SPSC queue and add optional bounded
  worker transport with callback-side one-attempt copies, explicit quiescent
  lifecycle, observable drops/errors and consumer-owned FP/epoch/age policies.

## 1.2.0.dev30

- Add optional `neon4SoATwoSumInterleaved4` rolling-pitch backend 5. It interleaves
  two independent lag pairs with the existing TwoSum arithmetic and explicit
  deferred8/startup8 schedules. Original backend values 0–4, type names,
  three-argument template arity, defaults, state and clocks remain unchanged.
- Add exact original29 state/query/FP, pending/frontier/wrap, cancellation,
  lifecycle/allocation and negative-control tests, plus a runnable example and
  the explicit replay-order API guide.
- Retain isolated prototype failures and source-bound native/ARM assembly
  evidence. Complete-consumer and device deadline qualification are separate;
  the new option is disabled unless the caller explicitly selects backend 5.
