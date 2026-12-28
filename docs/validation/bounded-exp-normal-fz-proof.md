# Revision002 before any scalar oracle/candidate output

The original proof mistakenly omitted the n=-1 tiny-negative region. It is
preserved and superseded by the explicit normal lower bound below. Header and
gates are unchanged. Only environment acceptance/rejection had executed.

# Explicit normal-input exp FZ proof (prospective)

The original066 API, gates and rejection contract are unchanged. New
`tryNormalDomainExp` accepts only binary64 normal x or signed zero in[-64,64].
Subnormal inputs and all nonfinite/out-of-domain inputs reject before arithmetic.
ARM RNE, masked traps, FZ16=DN=AFP=0 remain required; only FZ is allowed0/1.
Other targets retain original no-FTZ/no-DAZ policy. Fast math remains unsupported.

For n=0, r=x and no nonzero subnormal operand occurs. Quotient x/ln2 has
magnitude at least|x| for normal x, hence remains normal. For n!=0, rounded
n is in[-93,92]. The special n=-1 region -0.5<x<0 has first residual
r1=ln2High+x>0.19, so both residual operations remain normal directly.
Outside that region, |x|>=0.5 and x is a multiple of2^-53 or a coarser lattice. ln2High is an integer multiple of2^-53.
The exact first FMA difference is therefore zero or at least2^-53.
ln2Low is an integer multiple of2^-108; n*ln2Low and the second FMA's exact
sum are on that lattice. A nonzero residual is thus at least2^-108,
well above minimum normal2^-1022. Accepted r lies in[0,ln2High].

Every stored coefficient is positive normal. Each Horner FMA result is at
least its positive coefficient, and at most a small positive constant;
a tiny mathematical product is never rounded independently before its
normal addition. All FMA source operands and rounded results are normal
orzero. Scale2^n is normal; polynomial p is approximately[1,2], giving a
normal finite final product. Neither FZ input flushing nor result flushing
changes these accepted values. FP exception flags/errno/trap/event timing are
not claimed equal to libm. The original066 conditional error proof and frozen
floor9 relative1.6e-8 limit still apply; this is no universal monotonicity proof.

This argument needs actual FPCR0/1 native tests plus Decimal200/240 and the
unchanged complete-consumer gates. No CPU/speed/response/admission follows.
