	.type	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7forwardERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd,@function
_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7forwardERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd: // @_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7forwardERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd
.Lfunc_begin136:
	.loc	123 27 0                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:27:0
	.cfi_startproc
// %bb.0:
	//DEBUG_VALUE: forward:plan <- $x0
	//DEBUG_VALUE: forward:left <- $x1
	//DEBUG_VALUE: forward:right <- $x2
	//DEBUG_VALUE: forward:available <- $x3
	//DEBUG_VALUE: forward:outLeft <- $x4
	//DEBUG_VALUE: forward:outRight <- $x5
	//DEBUG_VALUE: forward:work <- $x6
	//DEBUG_VALUE: forward:workAvailable <- $x7
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d0
	sub	sp, sp, #112
	.cfi_def_cfa_offset 112
	str	d10, [sp, #16]                  // 8-byte Folded Spill
	stp	d9, d8, [sp, #24]               // 16-byte Folded Spill
	str	x30, [sp, #40]                  // 8-byte Folded Spill
	stp	x26, x25, [sp, #48]             // 16-byte Folded Spill
	stp	x24, x23, [sp, #64]             // 16-byte Folded Spill
	stp	x22, x21, [sp, #80]             // 16-byte Folded Spill
	stp	x20, x19, [sp, #96]             // 16-byte Folded Spill
	.cfi_offset w19, -8
	.cfi_offset w20, -16
	.cfi_offset w21, -24
	.cfi_offset w22, -32
	.cfi_offset w23, -40
	.cfi_offset w24, -48
	.cfi_offset w25, -56
	.cfi_offset w26, -64
	.cfi_offset w30, -72
	.cfi_offset b8, -80
	.cfi_offset b9, -88
	.cfi_offset b10, -96
	.cfi_remember_state
.Ltmp14093:
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	ldr	x20, [sp, #112]
	fmov	d8, d0
.Ltmp14094:
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	mov	x23, x7
.Ltmp14095:
	//DEBUG_VALUE: forward:workAvailable <- $x23
	mov	x19, x6
.Ltmp14096:
	//DEBUG_VALUE: forward:work <- $x19
	mov	x21, x5
.Ltmp14097:
	//DEBUG_VALUE: forward:outRight <- $x21
	mov	x22, x4
.Ltmp14098:
	//DEBUG_VALUE: forward:outLeft <- $x22
	mov	x25, x2
.Ltmp14099:
	//DEBUG_VALUE: forward:right <- $x25
	mov	x26, x1
.Ltmp14100:
	//DEBUG_VALUE: forward:left <- $x26
	mov	x24, x0
.Ltmp14101:
	//DEBUG_VALUE: forward:plan <- $x24
	.loc	123 28 13 prologue_end          // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:28:13
	str	x20, [sp]
	bl	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd
.Ltmp14102:
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	.loc	123 28 12 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:28:12
	tbz	w0, #0, .LBB136_18
.Ltmp14103:
// %bb.1:
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: forward:lmax <- 0.000000e+00
	//DEBUG_VALUE: forward:rmax <- 0.000000e+00
	//DEBUG_VALUE: forward:bound <- undef
	//DEBUG_VALUE: i <- 0
	.loc	123 32 9 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:32:9
	cbz	x20, .LBB136_13
.Ltmp14104:
// %bb.2:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- 0.000000e+00
	//DEBUG_VALUE: forward:lmax <- 0.000000e+00
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	ucvtf	d0, x20
	fmov	d1, #16.00000000
	mov	x9, #9218868437227405311        // =0x7fefffffffffffff
	movi	d9, #0000000000000000
	movi	d10, #0000000000000000
	mov	x8, xzr
	mov	x10, x20
	fmul	d0, d0, d1
	fmov	d1, x9
	mov	x9, #9218868437227405312        // =0x7ff0000000000000
	fdiv	d0, d1, d0
.Ltmp14105:
	//DEBUG_VALUE: forward:bound <- $d0
	b	.LBB136_6
.Ltmp14106:
	.p2align	4, , 8
.LBB136_3:                              //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	fmov	d4, x9
.Ltmp14107:
	.loc	123 33 16 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:33:16
	fcmp	d3, d4
	b.eq	.LBB136_19
	b.vs	.LBB136_19
.Ltmp14108:
// %bb.4:                               //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 16 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:16
	fmov	d3, x9
	.loc	123 33 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:33:16
	fcmp	d2, d3
	b.eq	.LBB136_19
	b.vs	.LBB136_19
.Ltmp14109:
// %bb.5:                               //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x10, $x20, $x26
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	.loc	123 35 18 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:35:18
	fcmp	d9, d1
.Ltmp14110:
	.loc	123 32 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:32:30
	add	x8, x8, #16
.Ltmp14111:
	.loc	123 35 18                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:35:18
	fcsel	d9, d1, d9, mi
.Ltmp14112:
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x10, $x20, $x25
	//DEBUG_VALUE: forward:lmax <- $d9
	.loc	123 36 18                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:36:18
	fcmp	d10, d2
	fcsel	d10, d2, d10, mi
.Ltmp14113:
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	.loc	123 32 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:32:30
	subs	x10, x10, #1
.Ltmp14114:
	.loc	123 32 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:32:9
	b.eq	.LBB136_15
.Ltmp14115:
.LBB136_6:                              // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x10, $x20, $x26
	.loc	51 426 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	add	x12, x26, x8
	ldr	d1, [x12, #8]
.Ltmp14116:
	.loc	123 33 36                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:33:36
	fcmp	d1, #0.0
	b.ne	.LBB136_18
.Ltmp14117:
// %bb.7:                               //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x10, $x20, $x25
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	add	x11, x25, x8
	ldr	d2, [x11, #8]
.Ltmp14118:
	.loc	123 33 59                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:33:59
	fcmp	d2, #0.0
	b.ne	.LBB136_18
.Ltmp14119:
// %bb.8:                               //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 34 31                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:34:31
	ldr	d4, [x12]
.Ltmp14120:
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] $d1
	.loc	123 0 31 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:31
	fabs	d3, d1
.Ltmp14121:
	//DEBUG_VALUE: finiteBounded:limit <- $d0
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d4
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] $d4
	mov	w0, wzr
.Ltmp14122:
	.loc	111 50 10 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__math/traits.h:50:10
	fabs	d1, d4
.Ltmp14123:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 34 45                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:34:45
	fcmp	d3, d0
	fccmp	d1, d0, #2, ls
	b.hi	.LBB136_19
.Ltmp14124:
// %bb.9:                               //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 45 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:45
	fmov	d4, x9
	.loc	123 34 45                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:34:45
	fcmp	d3, d4
	b.eq	.LBB136_19
	b.vs	.LBB136_19
.Ltmp14125:
// %bb.10:                              //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 45                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:45
	fmov	d3, x9
	.loc	123 34 45                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:34:45
	fcmp	d1, d3
	b.eq	.LBB136_19
	b.vs	.LBB136_19
.Ltmp14126:
// %bb.11:                              //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] $d2
	//DEBUG_VALUE: finiteBounded:limit <- $d0
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d2
	.loc	123 0 45                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:45
	fabs	d3, d2
	mov	w0, wzr
	.loc	123 33 16 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:33:16
	fcmp	d3, d0
	b.hi	.LBB136_19
.Ltmp14127:
// %bb.12:                              //   in Loop: Header=BB136_6 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x10, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 0 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:0
	ldr	d2, [x11]
.Ltmp14128:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d2
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] $d2
	fabs	d2, d2
.Ltmp14129:
	.loc	123 33 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:33:16
	fcmp	d2, d0
	b.ls	.LBB136_3
	b	.LBB136_19
.Ltmp14130:
.LBB136_13:
	//DEBUG_VALUE: forward:rmax <- 0.000000e+00
	//DEBUG_VALUE: forward:lmax <- 0.000000e+00
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 42 18 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:42:18
	mov	x0, x24
	mov	x1, x19
	mov	x2, x23
	mov	x3, x20
	mov	w4, wzr
	bl	_ZNK7dsp_lab7runtime17PreparedRadix2FFTILm8192EdE9runPrefixEPNSt3__17complexIdEEmmb
.Ltmp14131:
	mov	w8, w0
	mov	w0, wzr
.Ltmp14132:
	.loc	123 42 12 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:42:12
	tbz	w8, #0, .LBB136_19
.Ltmp14133:
.LBB136_14:
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 12                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:12
	mov	w0, #1                          // =0x1
	//DEBUG_VALUE: i <- 0
	b	.LBB136_19
.Ltmp14134:
.LBB136_15:
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: ratioEligible:a <- $d9
	//DEBUG_VALUE: ratioEligible:b <- $d10
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	.loc	123 95 23 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:23
	fcmp	d10, #0.0
	b.eq	.LBB136_20
.Ltmp14135:
// %bb.16:
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	//DEBUG_VALUE: ratioEligible:b <- $d10
	//DEBUG_VALUE: ratioEligible:a <- $d9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	fcmp	d9, #0.0
	b.eq	.LBB136_20
.Ltmp14136:
// %bb.17:
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	//DEBUG_VALUE: ratioEligible:b <- $d10
	//DEBUG_VALUE: ratioEligible:a <- $d9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:bound <- $d0
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: min<double>:__a <- undef
	//DEBUG_VALUE: min<double>:__b <- undef
	//DEBUG_VALUE: min<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: min<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: min<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	.loc	123 95 34 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:34
	fcmp	d10, d9
	fcsel	d0, d10, d9, mi
.Ltmp14137:
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double>:__a <- undef
	.loc	123 95 49                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:49
	fcmp	d9, d10
	fcsel	d1, d10, d9, mi
	.loc	123 95 62                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:62
	fdiv	d1, d1, d8
.Ltmp14138:
	.loc	123 38 12 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:38:12
	fcmp	d0, d1
	b.ge	.LBB136_20
.Ltmp14139:
.LBB136_18:
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 12 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:12
	mov	w0, wzr
.Ltmp14140:
.LBB136_19:
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 54 5 epilogue_begin is_stmt 1 // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:54:5
	ldp	x20, x19, [sp, #96]             // 16-byte Folded Reload
.Ltmp14141:
	//DEBUG_VALUE: forward:work <- [DW_OP_LLVM_entry_value 1] $x6
	ldp	x22, x21, [sp, #80]             // 16-byte Folded Reload
	ldp	x24, x23, [sp, #64]             // 16-byte Folded Reload
.Ltmp14142:
	//DEBUG_VALUE: forward:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: forward:workAvailable <- [DW_OP_LLVM_entry_value 1] $x7
	ldp	x26, x25, [sp, #48]             // 16-byte Folded Reload
.Ltmp14143:
	//DEBUG_VALUE: forward:left <- [DW_OP_LLVM_entry_value 1] $x1
	//DEBUG_VALUE: forward:right <- [DW_OP_LLVM_entry_value 1] $x2
	ldp	d9, d8, [sp, #24]               // 16-byte Folded Reload
.Ltmp14144:
	ldr	x30, [sp, #40]                  // 8-byte Folded Reload
	ldr	d10, [sp, #16]                  // 8-byte Folded Reload
	add	sp, sp, #112
	.cfi_def_cfa_offset 0
	.cfi_restore w19
	.cfi_restore w20
	.cfi_restore w21
	.cfi_restore w22
	.cfi_restore w23
	.cfi_restore w24
	.cfi_restore w25
	.cfi_restore w26
	.cfi_restore w30
	.cfi_restore b8
	.cfi_restore b9
	.cfi_restore b10
	ret
.Ltmp14145:
.LBB136_20:
	.cfi_restore_state
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- 0
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	cmp	x20, #24
.Ltmp14146:
	//DEBUG_VALUE: forward:rzero <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	//DEBUG_VALUE: forward:lzero <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	b.hs	.LBB136_51
.Ltmp14147:
// %bb.21:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	mov	x8, xzr
.Ltmp14148:
.LBB136_22:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	sub	w9, w20, w8
	ands	x10, x9, #0x3
	mov	x9, x8
	b.eq	.LBB136_26
.Ltmp14149:
// %bb.23:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- $x8
	.loc	123 41 22 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:22
	lsl	x9, x8, #4
.Ltmp14150:
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	cmp	x10, #1
.Ltmp14151:
	.loc	123 41 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:13
	add	x11, x19, x9
.Ltmp14152:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x26, $x9
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d0, [x26, x9]
.Ltmp14153:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x25, $x9
	.loc	51 425 72 is_stmt 0             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x25, x9]
.Ltmp14154:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:this <- undef
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 40 33 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	orr	x9, x8, #0x1
.Ltmp14155:
	//DEBUG_VALUE: i <- $x9
	.loc	123 41 20                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x11]
.Ltmp14156:
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	b.eq	.LBB136_26
.Ltmp14157:
// %bb.24:
	//DEBUG_VALUE: i <- $x9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- undef
	.loc	123 41 22                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:22
	lsl	x9, x9, #4
.Ltmp14158:
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	cmp	x10, #2
.Ltmp14159:
	.loc	123 41 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:13
	add	x11, x19, x9
.Ltmp14160:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x26, $x9
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d0, [x26, x9]
.Ltmp14161:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x25, $x9
	.loc	51 425 72 is_stmt 0             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x25, x9]
.Ltmp14162:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:this <- undef
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 40 33 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	add	x9, x8, #2
.Ltmp14163:
	//DEBUG_VALUE: i <- $x9
	.loc	123 41 20                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x11]
.Ltmp14164:
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	b.eq	.LBB136_26
.Ltmp14165:
// %bb.25:
	//DEBUG_VALUE: i <- $x9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- undef
	.loc	123 41 22                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:22
	lsl	x10, x9, #4
	.loc	123 40 33                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	add	x9, x8, #3
.Ltmp14166:
	//DEBUG_VALUE: i <- $x9
	.loc	123 41 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:13
	add	x11, x19, x10
.Ltmp14167:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x26, $x10
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d0, [x26, x10]
.Ltmp14168:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x25, $x10
	.loc	51 425 72 is_stmt 0             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x25, x10]
.Ltmp14169:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:this <- undef
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 41 20 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x11]
.Ltmp14170:
.LBB136_26:
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	sub	x8, x8, x20
	cmn	x8, #4
	b.hi	.LBB136_29
.Ltmp14171:
// %bb.27:
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	lsl	x8, x9, #4
	add	x11, x8, #32
	sub	x8, x20, x9
	add	x9, x19, x11
	add	x10, x26, x11
	add	x11, x25, x11
.Ltmp14172:
	.p2align	4, , 8
.LBB136_28:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_stack_value] undef
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d0, [x10, #-32]
.Ltmp14173:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	123 40 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:30
	subs	x8, x8, #4
.Ltmp14174:
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d1, [x11, #-32]
.Ltmp14175:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:this <- undef
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 41 20                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x9, #-32]
.Ltmp14176:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 16, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_plus, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d0, [x10, #-16]
.Ltmp14177:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 16, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_plus, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	51 425 72 is_stmt 0             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d1, [x11, #-16]
.Ltmp14178:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 41 20 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x9, #-16]
.Ltmp14179:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 32, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_plus, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d0, [x10]
.Ltmp14180:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 32, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_plus, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	51 425 72 is_stmt 0             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x11]
.Ltmp14181:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 41 20 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x9]
.Ltmp14182:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 48, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_plus, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d0, [x10, #16]
.Ltmp14183:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 48, DW_OP_consts 16, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_plus, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	123 40 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:30
	add	x10, x10, #64
.Ltmp14184:
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x11, #16]
.Ltmp14185:
	//DEBUG_VALUE: complex:__re <- $d0
	//DEBUG_VALUE: complex:__im <- $d1
	.loc	123 40 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:30
	add	x11, x11, #64
	.loc	123 41 20                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:20
	stp	d0, d1, [x9, #16]
.Ltmp14186:
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551615, DW_OP_LLVM_arg 0, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_minus, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 4, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] undef
	.loc	123 40 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:30
	add	x9, x9, #64
.Ltmp14187:
	.loc	123 40 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	b.ne	.LBB136_28
.Ltmp14188:
.LBB136_29:
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 42 18 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:42:18
	mov	x0, x24
	mov	x1, x19
	mov	x2, x23
	mov	x3, x20
	mov	w4, wzr
	bl	_ZNK7dsp_lab7runtime17PreparedRadix2FFTILm8192EdE9runPrefixEPNSt3__17complexIdEEmmb
.Ltmp14189:
	mov	w8, w0
	mov	w0, wzr
.Ltmp14190:
	.loc	123 42 12 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:42:12
	tbz	w8, #0, .LBB136_19
.Ltmp14191:
// %bb.30:
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- 0
	.loc	123 43 9 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:43:9
	cbz	x20, .LBB136_14
.Ltmp14192:
// %bb.31:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	mov	x8, #9218868437227405311        // =0x7fefffffffffffff
	mov	x10, #9218868437227405312       // =0x7ff0000000000000
	adrp	x9, .LCPI136_0
	ldr	q1, [x9, :lo12:.LCPI136_0]
	fmov	v0.2d, #0.50000000
	mov	x9, x20
	fmov	d2, x8
	mov	x8, x19
	dup	v3.2d, x10
.Ltmp14193:
.LBB136_32:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	movi	v4.2d, #0000000000000000
.Ltmp14194:
	//DEBUG_VALUE: leftBin:k <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: leftBin:n <- $x20
	//DEBUG_VALUE: leftBin:z <- $x19
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	.loc	123 118 12 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:118:12
	fcmp	d9, #0.0
.Ltmp14195:
	//DEBUG_VALUE: leftBin: <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	//DEBUG_VALUE: leftBin:lzero <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	.loc	123 0 12 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:12
	movi	v5.2d, #0000000000000000
	.loc	123 118 12                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:118:12
	b.eq	.LBB136_34
.Ltmp14196:
// %bb.33:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: leftBin:z <- $x19
	//DEBUG_VALUE: leftBin:n <- $x20
	//DEBUG_VALUE: leftBin:k <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: leftBin:a <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: leftBin:a <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	123 119 46 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:119:46
	udiv	x10, x9, x20
	.loc	123 119 22 is_stmt 0            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:119:22
	ldr	q6, [x8]
	.loc	123 119 46                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:119:46
	msub	x10, x10, x20, x9
.Ltmp14197:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: conj<double>:__c <- undef
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	q5, [x19, x10, lsl #4]
.Ltmp14198:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: operator+<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: operator+=<double>:__c <- undef
	//DEBUG_VALUE: operator+=<double>:this <- undef
	//DEBUG_VALUE: operator+<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator+<double>:__y <- undef
	//DEBUG_VALUE: operator+<double>:__x <- undef
	//DEBUG_VALUE: leftBin:b <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: leftBin:b <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	51 464 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:464:11
	fsub	v7.2d, v6.2d, v5.2d
	fadd	v5.2d, v6.2d, v5.2d
	ext	v5.16b, v7.16b, v5.16b, #8
.Ltmp14199:
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: operator*=:__re <- 5.000000e-01
	//DEBUG_VALUE: operator*=:this <- undef
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator*<double>:__y <- undef
	//DEBUG_VALUE: operator*<double>:__x <- undef
	.loc	51 446 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:446:11
	fmul	v5.2d, v5.2d, v0.2d
.Ltmp14200:
.LBB136_34:                             //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: l <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: l <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: rightBin:z <- $x19
	//DEBUG_VALUE: rightBin:n <- $x20
	//DEBUG_VALUE: rightBin:k <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	.loc	123 124 12                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:124:12
	fcmp	d10, #0.0
.Ltmp14201:
	//DEBUG_VALUE: rightBin:rzero <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	//DEBUG_VALUE: rightBin: <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	b.eq	.LBB136_36
.Ltmp14202:
// %bb.35:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: rightBin:k <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: rightBin:n <- $x20
	//DEBUG_VALUE: rightBin:z <- $x19
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 125 44                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:125:44
	udiv	x10, x9, x20
.Ltmp14203:
	.loc	51 603 16                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:603:16
	ldr	q6, [x8]
.Ltmp14204:
	.loc	123 125 44                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:125:44
	msub	x10, x10, x20, x9
.Ltmp14205:
	//DEBUG_VALUE: operator-<double>:__y <- undef
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: conj<double>:__c <- undef
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	q4, [x19, x10, lsl #4]
.Ltmp14206:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: operator-<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: operator-=<double>:__c <- undef
	//DEBUG_VALUE: operator-=<double>:this <- undef
	//DEBUG_VALUE: operator-<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator-<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x9, $x20, $x19
	.loc	51 469 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:469:11
	fsub	v7.2d, v6.2d, v4.2d
	fadd	v4.2d, v6.2d, v4.2d
	mov	v7.d[1], v4.d[1]
.Ltmp14207:
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: rightBin:a <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: rightBin:a <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	123 126 41                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:126:41
	fmul	v4.2d, v7.2d, v1.2d
.Ltmp14208:
	//DEBUG_VALUE: complex:__im <- undef
	//DEBUG_VALUE: complex:__re <- undef
	//DEBUG_VALUE: complex:this <- undef
.LBB136_36:                             //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 0 41 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:41
	fabs	v5.2d, v5.2d
.Ltmp14209:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	mov	w0, wzr
	mov	d6, v5.d[1]
.Ltmp14210:
	.loc	123 46 63 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:46:63
	fcmp	d6, d2
	b.hi	.LBB136_19
.Ltmp14211:
// %bb.37:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 63 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:63
	fcmgt	v6.2d, v5.2d, v3.2d
	fcmgt	v7.2d, v3.2d, v5.2d
	orr	v6.16b, v7.16b, v6.16b
	mvn	v6.16b, v6.16b
	xtn	v6.2s, v6.2d
	mov	w10, v6.s[1]
	tbnz	w10, #0, .LBB136_19
.Ltmp14212:
// %bb.38:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	fmov	w10, s6
	tbnz	w10, #0, .LBB136_19
.Ltmp14213:
// %bb.39:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 46 63                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:46:63
	fcmp	d5, d2
	b.hi	.LBB136_19
.Ltmp14214:
// %bb.40:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x9, $x20
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 0 63                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:63
	fabs	v4.2d, v4.2d
.Ltmp14215:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	mov	w0, wzr
.Ltmp14216:
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x9
	mov	d5, v4.d[1]
	.loc	123 46 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:46:16
	fcmp	d5, d2
	b.hi	.LBB136_19
.Ltmp14217:
// %bb.41:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x9
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 16                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:16
	fcmgt	v5.2d, v4.2d, v3.2d
	fcmgt	v6.2d, v3.2d, v4.2d
	orr	v5.16b, v6.16b, v5.16b
	mvn	v5.16b, v5.16b
	xtn	v5.2s, v5.2d
	mov	w10, v5.s[1]
	tbnz	w10, #0, .LBB136_19
.Ltmp14218:
// %bb.42:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x9
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	fmov	w10, s5
	tbnz	w10, #0, .LBB136_19
.Ltmp14219:
// %bb.43:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 46 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:46:16
	fcmp	d4, d2
	b.hi	.LBB136_19
.Ltmp14220:
// %bb.44:                              //   in Loop: Header=BB136_32 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x9
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	123 43 30 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:43:30
	subs	x9, x9, #1
.Ltmp14221:
	add	x8, x8, #16
.Ltmp14222:
	.loc	123 43 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:43:9
	b.ne	.LBB136_32
.Ltmp14223:
// %bb.45:
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 9                         // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	adrp	x8, .LCPI136_1
	ldr	q1, [x8, :lo12:.LCPI136_1]
	mov	x8, x19
	mov	x9, x20
	mov	w0, #1                          // =0x1
	b	.LBB136_47
.Ltmp14224:
.LBB136_46:                             //   in Loop: Header=BB136_47 Depth=1
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 49 30 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:49:30
	subs	x9, x9, #1
	add	x22, x22, #16
.Ltmp14225:
	//DEBUG_VALUE: forward:outLeft <- [DW_OP_LLVM_entry_value 1] $x4
	add	x8, x8, #16
.Ltmp14226:
	.loc	123 51 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:51:24
	str	q2, [x21], #16
.Ltmp14227:
	//DEBUG_VALUE: forward:outRight <- [DW_OP_LLVM_entry_value 1] $x5
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] undef
	.loc	123 0 24 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:24
	b.eq	.LBB136_19
.Ltmp14228:
.LBB136_47:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	movi	v2.2d, #0000000000000000
.Ltmp14229:
	//DEBUG_VALUE: leftBin:k <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] undef
	//DEBUG_VALUE: leftBin:n <- undef
	//DEBUG_VALUE: leftBin:z <- $x19
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] undef
	.loc	123 118 12 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:118:12
	fcmp	d9, #0.0
.Ltmp14230:
	//DEBUG_VALUE: leftBin: <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	//DEBUG_VALUE: leftBin:lzero <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	.loc	123 0 12 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:12
	movi	v3.2d, #0000000000000000
	.loc	123 118 12                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:118:12
	b.eq	.LBB136_49
.Ltmp14231:
// %bb.48:                              //   in Loop: Header=BB136_47 Depth=1
	//DEBUG_VALUE: leftBin:z <- $x19
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	//DEBUG_VALUE: leftBin:a <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: leftBin:a <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	123 119 46 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:119:46
	udiv	x10, x9, x20
	.loc	123 119 22 is_stmt 0            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:119:22
	ldr	q4, [x8]
.Ltmp14232:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: operator+<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: operator+=<double>:__c <- undef
	//DEBUG_VALUE: operator+=<double>:this <- undef
	//DEBUG_VALUE: operator+<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator+<double>:__y <- undef
	//DEBUG_VALUE: operator+<double>:__x <- undef
	//DEBUG_VALUE: leftBin:b <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: leftBin:b <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	123 119 46                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:119:46
	msub	x10, x10, x20, x9
.Ltmp14233:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: conj<double>:__c <- undef
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	q3, [x19, x10, lsl #4]
.Ltmp14234:
	.loc	51 463 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:463:11
	fadd	v5.2d, v4.2d, v3.2d
	fsub	v3.2d, v4.2d, v3.2d
	mov	v5.d[1], v3.d[1]
.Ltmp14235:
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: operator*=:__re <- 5.000000e-01
	//DEBUG_VALUE: operator*=:this <- undef
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator*<double>:__y <- undef
	//DEBUG_VALUE: operator*<double>:__x <- undef
	.loc	51 445 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:445:11
	fmul	v3.2d, v5.2d, v0.2d
.Ltmp14236:
.LBB136_49:                             //   in Loop: Header=BB136_47 Depth=1
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 124 12                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:124:12
	fcmp	d10, #0.0
.Ltmp14237:
	//DEBUG_VALUE: rightBin:rzero <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	//DEBUG_VALUE: rightBin: <- [DW_OP_LLVM_convert 1 7, DW_OP_LLVM_convert 8 7, DW_OP_stack_value] undef
	.loc	123 50 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:50:23
	str	q3, [x22]
.Ltmp14238:
	//DEBUG_VALUE: rightBin:k <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] undef
	//DEBUG_VALUE: rightBin:n <- undef
	//DEBUG_VALUE: rightBin:z <- $x19
	.loc	123 124 12                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:124:12
	b.eq	.LBB136_46
.Ltmp14239:
// %bb.50:                              //   in Loop: Header=BB136_47 Depth=1
	//DEBUG_VALUE: rightBin:z <- $x19
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 125 44                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:125:44
	udiv	x10, x9, x20
.Ltmp14240:
	.loc	51 603 16                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:603:16
	ldr	q3, [x8]
.Ltmp14241:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: operator-<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: operator-=<double>:__c <- undef
	//DEBUG_VALUE: operator-=<double>:this <- undef
	//DEBUG_VALUE: operator-<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	123 125 44                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:125:44
	msub	x10, x10, x20, x9
.Ltmp14242:
	//DEBUG_VALUE: operator-<double>:__y <- undef
	//DEBUG_VALUE: operator-<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 0, DW_OP_plus, DW_OP_stack_value] undef
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: conj<double>:__c <- undef
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	q2, [x19, x10, lsl #4]
.Ltmp14243:
	.loc	51 470 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:470:11
	fadd	v4.2d, v3.2d, v2.2d
	fsub	v2.2d, v3.2d, v2.2d
	ext	v2.16b, v4.16b, v2.16b, #8
.Ltmp14244:
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: rightBin:a <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: rightBin:a <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	123 126 25                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:126:25
	fmul	v2.2d, v2.2d, v1.2d
.Ltmp14245:
	//DEBUG_VALUE: complex:__im <- undef
	//DEBUG_VALUE: complex:__re <- undef
	//DEBUG_VALUE: complex:this <- undef
	.loc	123 0 25 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:25
	b	.LBB136_46
.Ltmp14246:
.LBB136_51:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 40 9 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	sub	x9, x20, #1
	mov	x8, xzr
	lsl	x10, x9, #4
	add	x11, x19, x10
	cmp	x11, x19
	b.lo	.LBB136_22
.Ltmp14247:
// %bb.52:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	add	x11, x19, #8
	add	x10, x11, x10
	cmp	x10, x11
	b.lo	.LBB136_22
.Ltmp14248:
// %bb.53:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	lsr	x9, x9, #60
	cbnz	x9, .LBB136_22
.Ltmp14249:
// %bb.54:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	lsl	x8, x20, #4
	sub	x9, x8, #8
	add	x8, x19, x8
	add	x10, x25, x9
	cmp	x10, x19
	add	x10, x26, x9
	ccmp	x8, x25, #0, hi
	cset	w9, hi
	cmp	x8, x26
	ccmp	x10, x19, #0, hi
	mov	x8, xzr
	b.hi	.LBB136_22
.Ltmp14250:
// %bb.55:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 0 9                         // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	tbnz	w9, #0, .LBB136_22
.Ltmp14251:
// %bb.56:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	and	x8, x20, #0xfffffffffffffffe
	add	x9, x26, #16
	add	x10, x25, #16
	mov	x11, x8
	mov	x12, x19
.Ltmp14252:
.LBB136_57:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d0, [x9, #-16]
.Ltmp14253:
	.loc	123 40 33                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	subs	x11, x11, #2
	.loc	123 41 37                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:37
	ld1	{ v0.d }[1], [x9]
	.loc	123 40 33                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	add	x9, x9, #32
.Ltmp14254:
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d1, [x10, #-16]
.Ltmp14255:
	.loc	123 41 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:41:13
	ld1	{ v1.d }[1], [x10]
	.loc	123 40 33                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	add	x10, x10, #32
.Ltmp14256:
	.loc	123 40 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	st2	{ v0.2d, v1.2d }, [x12], #32
.Ltmp14257:
	.loc	123 40 33                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:33
	b.ne	.LBB136_57
.Ltmp14258:
// %bb.58:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: forward:rmax <- $d10
	//DEBUG_VALUE: forward:lmax <- $d9
	//DEBUG_VALUE: forward:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: forward:plan <- $x24
	//DEBUG_VALUE: forward:left <- $x26
	//DEBUG_VALUE: forward:right <- $x25
	//DEBUG_VALUE: forward:outLeft <- $x22
	//DEBUG_VALUE: forward:outRight <- $x21
	//DEBUG_VALUE: forward:work <- $x19
	//DEBUG_VALUE: forward:workAvailable <- $x23
	//DEBUG_VALUE: forward:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: forward:n <- [DW_OP_plus_uconst 112] [$sp+0]
	.loc	123 40 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:40:9
	cmp	x8, x20
	b.ne	.LBB136_22
	b	.LBB136_29
.Ltmp14259:
.Lfunc_end136:
	.size	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7forwardERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd, .Lfunc_end136-_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7forwardERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd

	.type	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd,@function
_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd: // @_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd
.Lfunc_begin137:
	.loc	123 109 0 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:109:0
	.cfi_startproc
// %bb.0:
	//DEBUG_VALUE: valid:plan <- $x0
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: prepared:this <- $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	ldr	x8, [sp]
.Ltmp14260:
	.loc	52 54 45 prologue_end           // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_prepared_fft.hpp:54:45
	ldr	x9, [x0]
	mov	w0, wzr
.Ltmp14261:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	.loc	123 110 31                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:31
	cmp	x8, #2
	ccmp	x9, #0, #4, hs
	b.ne	.LBB137_2
.Ltmp14262:
.LBB137_1:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 110 9 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:9
	ret
.Ltmp14263:
.LBB137_2:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 110 53                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:53
	cmp	x3, x8
	b.lo	.LBB137_1
.Ltmp14264:
// %bb.3:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cmp	x8, #2, lsl #12                 // =8192
	b.hi	.LBB137_1
.Ltmp14265:
// %bb.4:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cmp	x9, x8
	b.lo	.LBB137_1
.Ltmp14266:
// %bb.5:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 53                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:53
	fmov	d1, x8
	cnt	v1.8b, v1.8b
	uaddlv	h1, v1.8b
	fmov	w9, s1
	.loc	123 110 53                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:53
	cmp	x9, #1
	b.hi	.LBB137_1
.Ltmp14267:
// %bb.6:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 53                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:53
	mov	w0, wzr
	.loc	123 111 57 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:111:57
	cbz	x6, .LBB137_1
.Ltmp14268:
// %bb.7:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cbz	x5, .LBB137_1
.Ltmp14269:
// %bb.8:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cbz	x4, .LBB137_1
.Ltmp14270:
// %bb.9:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cbz	x2, .LBB137_1
.Ltmp14271:
// %bb.10:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cbz	x1, .LBB137_1
.Ltmp14272:
// %bb.11:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	cmp	x7, x8
	b.lo	.LBB137_1
.Ltmp14273:
// %bb.12:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d0
	.loc	123 0 57 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:57
	fmov	d1, #1.00000000
	mov	w0, wzr
	.loc	123 112 33 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:112:33
	fcmp	d0, d1
	b.lt	.LBB137_1
.Ltmp14274:
// %bb.13:
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:ratio <- $d0
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 33 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:33
	mov	x9, #9218868437227405312        // =0x7ff0000000000000
	fabs	d0, d0
.Ltmp14275:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	fmov	d1, x9
	.loc	123 112 33                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:112:33
	fcmp	d0, d1
	b.eq	.LBB137_1
	b.vs	.LBB137_1
.Ltmp14276:
// %bb.14:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: overlap:a <- $x4
	//DEBUG_VALUE: overlap:b <- $x5
	//DEBUG_VALUE: overlap:n <- undef
	//DEBUG_VALUE: overlap:x <- $x4
	//DEBUG_VALUE: overlap:y <- $x5
	//DEBUG_VALUE: overlap:bytes <- [DW_OP_constu 4, DW_OP_shl, DW_OP_stack_value] undef
	.loc	123 104 16 is_stmt 1            // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:104:16
	sub	x9, x5, x4
	subs	x10, x4, x5
	.loc	123 103 27                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:103:27
	lsl	x8, x8, #4
.Ltmp14277:
	//DEBUG_VALUE: overlap:bytes <- $x8
	.loc	123 104 16                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:104:16
	csel	x9, x10, x9, hi
.Ltmp14278:
	.loc	123 112 69                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:112:69
	cmp	x9, x8
	b.hs	.LBB137_16
.Ltmp14279:
// %bb.15:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 69 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:69
	mov	w0, wzr
	.loc	123 110 9 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:9
	ret
.Ltmp14280:
.LBB137_16:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: overlap:a <- $x6
	//DEBUG_VALUE: overlap:b <- $x1
	//DEBUG_VALUE: overlap:n <- undef
	//DEBUG_VALUE: overlap:x <- $x6
	//DEBUG_VALUE: overlap:y <- $x1
	//DEBUG_VALUE: overlap:bytes <- [DW_OP_constu 4, DW_OP_shl, DW_OP_stack_value] undef
	.loc	123 104 16                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:104:16
	sub	x9, x1, x6
	subs	x10, x6, x1
	csel	x9, x10, x9, hi
.Ltmp14281:
	//DEBUG_VALUE: overlap:bytes <- $x8
	.loc	123 113 31                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:113:31
	cmp	x9, x8
	b.hs	.LBB137_18
.Ltmp14282:
// %bb.17:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 31 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:31
	mov	w0, wzr
	.loc	123 110 9 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:9
	ret
.Ltmp14283:
.LBB137_18:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: overlap:a <- $x6
	//DEBUG_VALUE: overlap:b <- $x2
	//DEBUG_VALUE: overlap:n <- undef
	//DEBUG_VALUE: overlap:y <- $x2
	//DEBUG_VALUE: overlap:bytes <- [DW_OP_constu 4, DW_OP_shl, DW_OP_stack_value] undef
	.loc	123 104 16                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:104:16
	sub	x9, x2, x6
	subs	x10, x6, x2
	csel	x9, x10, x9, hi
.Ltmp14284:
	//DEBUG_VALUE: overlap:bytes <- $x8
	.loc	123 113 51                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:113:51
	cmp	x9, x8
	//DEBUG_VALUE: overlap:x <- $x6
	b.hs	.LBB137_20
.Ltmp14285:
// %bb.19:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 51 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:51
	mov	w0, wzr
	.loc	123 110 9 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:9
	ret
.Ltmp14286:
.LBB137_20:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: overlap:a <- $x6
	//DEBUG_VALUE: overlap:b <- $x4
	//DEBUG_VALUE: overlap:n <- undef
	//DEBUG_VALUE: overlap:bytes <- [DW_OP_constu 4, DW_OP_shl, DW_OP_stack_value] undef
	.loc	123 104 16                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:104:16
	sub	x9, x4, x6
	subs	x10, x6, x4
	csel	x9, x10, x9, hi
.Ltmp14287:
	//DEBUG_VALUE: overlap:bytes <- $x8
	.loc	123 113 72                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:113:72
	cmp	x9, x8
	//DEBUG_VALUE: overlap:y <- undef
	//DEBUG_VALUE: overlap:x <- $x6
	b.hs	.LBB137_22
.Ltmp14288:
// %bb.21:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	.loc	123 0 72 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:72
	mov	w0, wzr
	.loc	123 110 9 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:9
	ret
.Ltmp14289:
.LBB137_22:
	//DEBUG_VALUE: valid:ratio <- [DW_OP_LLVM_entry_value 1] $d0
	//DEBUG_VALUE: valid:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: valid:n <- [$sp+0]
	//DEBUG_VALUE: valid:workAvailable <- $x7
	//DEBUG_VALUE: valid:work <- $x6
	//DEBUG_VALUE: valid:oright <- $x5
	//DEBUG_VALUE: valid:ol <- $x4
	//DEBUG_VALUE: valid:available <- $x3
	//DEBUG_VALUE: valid:r <- $x2
	//DEBUG_VALUE: valid:l <- $x1
	//DEBUG_VALUE: overlap:a <- $x6
	//DEBUG_VALUE: overlap:b <- $x5
	//DEBUG_VALUE: overlap:n <- undef
	//DEBUG_VALUE: overlap:bytes <- [DW_OP_constu 4, DW_OP_shl, DW_OP_stack_value] undef
	.loc	123 104 16                      // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:104:16
	sub	x9, x5, x6
	subs	x10, x6, x5
	csel	x9, x10, x9, hi
.Ltmp14290:
	//DEBUG_VALUE: overlap:bytes <- $x8
	cmp	x9, x8
	cset	w0, hs
.Ltmp14291:
	//DEBUG_VALUE: overlap:y <- undef
	//DEBUG_VALUE: overlap:x <- undef
	.loc	123 110 9                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:110:9
	ret
.Ltmp14292:
.Lfunc_end137:
	.size	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd, .Lfunc_end137-_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd

	.type	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7inverseERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmdd,@function
_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7inverseERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmdd: // @_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7inverseERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmdd
.Lfunc_begin147:
	.loc	123 63 0                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:63:0
	.cfi_startproc
// %bb.0:
	//DEBUG_VALUE: inverse:plan <- $x0
	//DEBUG_VALUE: inverse:left <- $x1
	//DEBUG_VALUE: inverse:right <- $x2
	//DEBUG_VALUE: inverse:available <- $x3
	//DEBUG_VALUE: inverse:outLeft <- $x4
	//DEBUG_VALUE: inverse:outRight <- $x5
	//DEBUG_VALUE: inverse:work <- $x6
	//DEBUG_VALUE: inverse:workAvailable <- $x7
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d0
	//DEBUG_VALUE: inverse:inputScale <- $d1
	sub	sp, sp, #128
	.cfi_def_cfa_offset 128
	str	d10, [sp, #32]                  // 8-byte Folded Spill
	stp	d9, d8, [sp, #40]               // 16-byte Folded Spill
	str	x30, [sp, #56]                  // 8-byte Folded Spill
	stp	x26, x25, [sp, #64]             // 16-byte Folded Spill
	stp	x24, x23, [sp, #80]             // 16-byte Folded Spill
	stp	x22, x21, [sp, #96]             // 16-byte Folded Spill
	stp	x20, x19, [sp, #112]            // 16-byte Folded Spill
	.cfi_offset w19, -8
	.cfi_offset w20, -16
	.cfi_offset w21, -24
	.cfi_offset w22, -32
	.cfi_offset w23, -40
	.cfi_offset w24, -48
	.cfi_offset w25, -56
	.cfi_offset w26, -64
	.cfi_offset w30, -72
	.cfi_offset b8, -80
	.cfi_offset b9, -88
	.cfi_offset b10, -96
	.cfi_remember_state
.Ltmp15578:
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	ldr	x22, [sp, #128]
                                        // kill: def $d1 killed $d1 def $q1
	str	q1, [sp, #16]                   // 16-byte Folded Spill
.Ltmp15579:
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	fmov	d8, d0
.Ltmp15580:
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	mov	x23, x7
.Ltmp15581:
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	mov	x20, x6
.Ltmp15582:
	//DEBUG_VALUE: inverse:work <- $x20
	mov	x19, x5
.Ltmp15583:
	//DEBUG_VALUE: inverse:outRight <- $x19
	mov	x21, x4
.Ltmp15584:
	//DEBUG_VALUE: inverse:outLeft <- $x21
	mov	x25, x2
.Ltmp15585:
	//DEBUG_VALUE: inverse:right <- $x25
	mov	x26, x1
.Ltmp15586:
	//DEBUG_VALUE: inverse:left <- $x26
	mov	x24, x0
.Ltmp15587:
	//DEBUG_VALUE: inverse:plan <- $x24
	.loc	123 64 13 prologue_end          // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:64:13
	str	x22, [sp]
	bl	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE5validERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmd
.Ltmp15588:
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	.loc	123 65 41                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:65:41
	tbz	w0, #0, .LBB147_37
.Ltmp15589:
// %bb.1:
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: isfinite<double, 0>:__x <- [DW_OP_plus_uconst 16] [$sp+0]
	.loc	123 0 41 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:41
	ldr	q18, [sp, #16]                  // 16-byte Folded Reload
.Ltmp15590:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d18
	mov	x9, #-4503599627370496          // =0xfff0000000000000
	.loc	123 65 69                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:65:69
	fmov	x8, d18
	and	x10, x8, #0x7fffffffffffffff
	cmp	x8, #0
	add	x9, x10, x9
	mov	w10, #1022                      // =0x3fe
	lsr	x9, x9, #53
	sub	x8, x8, #1
	ccmp	x9, x10, #2, ge
	mov	x9, #4503599627370494           // =0xffffffffffffe
	ccmp	x8, x9, #0, hi
	b.hi	.LBB147_37
.Ltmp15591:
// %bb.2:
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: inverse:lmax <- 0.000000e+00
	//DEBUG_VALUE: inverse:rmax <- 0.000000e+00
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: inverse:bound <- undef
	//DEBUG_VALUE: i <- 0
	.loc	123 69 9 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:69:9
	cbz	x22, .LBB147_25
.Ltmp15592:
// %bb.3:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: inverse:rmax <- 0.000000e+00
	//DEBUG_VALUE: inverse:lmax <- 0.000000e+00
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	ucvtf	d0, x22
	fmov	d1, #16.00000000
	fmov	d2, #1.00000000
	mov	x8, #9218868437227405311        // =0x7fefffffffffffff
	movi	d10, #0000000000000000
	movi	d9, #0000000000000000
	.loc	123 69 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:69:9
	add	x9, x26, #8
	mov	x10, #9218868437227405312       // =0x7ff0000000000000
	fmul	d0, d0, d1
	fmaxnm	d1, d18, d2
	mov	x11, x22
	fmul	d0, d0, d1
	fmov	d1, x8
	add	x8, x25, #8
.Ltmp15593:
	.loc	123 0 0                         // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:0
	fdiv	d0, d1, d0
.Ltmp15594:
	//DEBUG_VALUE: inverse:bound <- $d0
	.p2align	4, , 8
.LBB147_4:                              // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	.loc	123 70 31 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:31
	ldur	d4, [x9, #-8]
.Ltmp15595:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d4
	//DEBUG_VALUE: finiteBounded:limit <- $d0
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] $d4
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	123 0 31 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:31
	mov	w0, wzr
.Ltmp15596:
	.loc	111 50 10 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__math/traits.h:50:10
	fabs	d1, d4
.Ltmp15597:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 70 45                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:45
	fcmp	d1, d0
	b.hi	.LBB147_38
.Ltmp15598:
// %bb.5:                               //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 0 45 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:45
	fmov	d2, x10
	.loc	123 70 45                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:45
	fcmp	d1, d2
	b.eq	.LBB147_38
	b.vs	.LBB147_38
.Ltmp15599:
// %bb.6:                               //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 45                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:45
	ldr	d5, [x9]
.Ltmp15600:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d5
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] $d5
	fmov	d3, x10
	fabs	d2, d5
	.loc	123 70 45                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:45
	fcmp	d2, d3
	b.eq	.LBB147_38
	b.vs	.LBB147_38
.Ltmp15601:
// %bb.7:                               //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	fcmp	d2, d0
	b.hi	.LBB147_38
.Ltmp15602:
// %bb.8:                               //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 70 62                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:62
	ldur	d6, [x8, #-8]
.Ltmp15603:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d6
	//DEBUG_VALUE: finiteBounded:limit <- $d0
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] $d6
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	123 0 62                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:62
	mov	w0, wzr
.Ltmp15604:
	.loc	111 50 10 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__math/traits.h:50:10
	fabs	d3, d6
.Ltmp15605:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 70 77                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:77
	fcmp	d3, d0
	b.hi	.LBB147_38
.Ltmp15606:
// %bb.9:                               //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 0 77 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:77
	fmov	d7, x10
	.loc	123 70 77                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:77
	fcmp	d3, d7
	b.eq	.LBB147_38
	b.vs	.LBB147_38
.Ltmp15607:
// %bb.10:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 77                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:77
	ldr	d16, [x8]
.Ltmp15608:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d16
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] $d16
	fmov	d17, x10
	fabs	d7, d16
	.loc	123 70 77                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:77
	fcmp	d7, d17
	b.eq	.LBB147_38
	b.vs	.LBB147_38
.Ltmp15609:
// %bb.11:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	fcmp	d7, d0
	b.hi	.LBB147_38
.Ltmp15610:
// %bb.12:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 71 45 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:71:45
	udiv	x12, x11, x22
	mov	w0, wzr
	msub	x12, x12, x22, x11
	.loc	123 71 35 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:71:35
	add	x13, x26, x12, lsl #4
.Ltmp15611:
	//DEBUG_VALUE: real:this <- $x13
	//DEBUG_VALUE: conj<double>:__c <- $x13
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d17, [x13]
.Ltmp15612:
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x26
	//DEBUG_VALUE: operator==<double>:__y <- undef
	//DEBUG_VALUE: operator==<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x26
	//DEBUG_VALUE: operator!=<double>:__y <- undef
	//DEBUG_VALUE: operator!=<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x26
	//DEBUG_VALUE: imag:this <- $x13
	.loc	123 71 49                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:71:49
	fcmp	d4, d17
	b.ne	.LBB147_38
.Ltmp15613:
// %bb.13:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 71 0 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:71:0
	ldr	d4, [x13, #8]
	fneg	d4, d4
	.loc	123 71 49                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:71:49
	fcmp	d5, d4
	b.ne	.LBB147_38
.Ltmp15614:
// %bb.14:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 72 36 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:72:36
	add	x12, x25, x12, lsl #4
.Ltmp15615:
	//DEBUG_VALUE: real:this <- $x12
	//DEBUG_VALUE: conj<double>:__c <- $x12
	.loc	123 0 36 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:36
	mov	w0, wzr
.Ltmp15616:
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d4, [x12]
.Ltmp15617:
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x25
	//DEBUG_VALUE: operator==<double>:__y <- undef
	//DEBUG_VALUE: operator==<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x25
	//DEBUG_VALUE: operator!=<double>:__y <- undef
	//DEBUG_VALUE: operator!=<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x25
	//DEBUG_VALUE: imag:this <- $x12
	.loc	123 70 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:16
	fcmp	d6, d4
	b.ne	.LBB147_38
.Ltmp15618:
// %bb.15:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 0 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:0
	ldr	d4, [x12, #8]
	fneg	d4, d4
	.loc	123 70 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:70:16
	fcmp	d16, d4
	b.ne	.LBB147_38
.Ltmp15619:
// %bb.16:                              //   in Loop: Header=BB147_4 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x26
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x26
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	.loc	116 41 20 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__algorithm/comp.h:41:20
	fcmp	d1, d2
.Ltmp15620:
	.loc	123 69 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:69:30
	add	x8, x8, #16
	add	x9, x9, #16
.Ltmp15621:
	.loc	116 41 20                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__algorithm/comp.h:41:20
	fcsel	d1, d2, d1, mi
.Ltmp15622:
	.loc	123 73 18                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:73:18
	fcmp	d10, d1
	fcsel	d10, d1, d10, mi
.Ltmp15623:
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double>:__a <- undef
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x25
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 16, DW_OP_mul, DW_OP_LLVM_arg 2, DW_OP_plus, DW_OP_stack_value] $x11, $x22, $x25
	//DEBUG_VALUE: inverse:lmax <- $d10
	.loc	116 41 20                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__algorithm/comp.h:41:20
	fcmp	d3, d7
	fcsel	d1, d7, d3, mi
.Ltmp15624:
	.loc	123 74 18                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:74:18
	fcmp	d9, d1
	fcsel	d9, d1, d9, mi
.Ltmp15625:
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x11, $x22
	//DEBUG_VALUE: inverse:rmax <- $d9
	.loc	123 69 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:69:30
	subs	x11, x11, #1
.Ltmp15626:
	.loc	123 69 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:69:9
	b.ne	.LBB147_4
.Ltmp15627:
// %bb.17:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: ratioEligible:a <- $d10
	//DEBUG_VALUE: ratioEligible:b <- $d9
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	.loc	123 95 23 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:23
	fcmp	d9, #0.0
	b.eq	.LBB147_20
.Ltmp15628:
// %bb.18:
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	//DEBUG_VALUE: ratioEligible:b <- $d9
	//DEBUG_VALUE: ratioEligible:a <- $d10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	fcmp	d10, #0.0
	b.eq	.LBB147_20
.Ltmp15629:
// %bb.19:
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	//DEBUG_VALUE: ratioEligible:b <- $d9
	//DEBUG_VALUE: ratioEligible:a <- $d10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:bound <- $d0
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: min<double>:__a <- undef
	//DEBUG_VALUE: min<double>:__b <- undef
	//DEBUG_VALUE: min<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: min<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: min<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	.loc	123 95 34 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:34
	fcmp	d9, d10
	fcsel	d0, d9, d10, mi
.Ltmp15630:
	//DEBUG_VALUE: operator()<double, double>:__rhs <- undef
	//DEBUG_VALUE: operator()<double, double>:__lhs <- undef
	//DEBUG_VALUE: operator()<double, double>:this <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__b <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__a <- undef
	//DEBUG_VALUE: max<double, std::__1::__less<void, void> >:__comp <- undef
	//DEBUG_VALUE: max<double>:__b <- undef
	//DEBUG_VALUE: max<double>:__a <- undef
	.loc	123 95 49                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:49
	fcmp	d10, d9
	fcsel	d1, d9, d10, mi
	.loc	123 95 62                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:95:62
	fdiv	d1, d1, d8
.Ltmp15631:
	.loc	123 76 12 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:76:12
	fcmp	d0, d1
	b.lt	.LBB147_37
.Ltmp15632:
.LBB147_20:
	//DEBUG_VALUE: ratioEligible:limit <- $d8
	//DEBUG_VALUE: ratioEligible:b <- $d9
	//DEBUG_VALUE: ratioEligible:a <- $d10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- 0
	.loc	123 0 12 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:12
	mov	x8, xzr
	fmov	d0, #1.00000000
	b	.LBB147_23
.Ltmp15633:
	.p2align	4, , 8
.LBB147_21:                             //   in Loop: Header=BB147_23 Depth=1
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: operator*<double>:__y <- undef
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator*=:this <- undef
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	51 709 16 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:709:16
	ldr	q2, [x25, x8, lsl #4]
.Ltmp15634:
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: operator*=:this <- undef
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: operator*=:__re <- $d18
	//DEBUG_VALUE: operator*<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x26, $x8
	.loc	51 445 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:445:11
	fmul	v1.2d, v1.2d, v18.d[0]
.Ltmp15635:
	//DEBUG_VALUE: operator*<double>:__y <- undef
	//DEBUG_VALUE: operator*<double>:__x <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x25, $x8
	//DEBUG_VALUE: operator*=:__re <- $d18
	//DEBUG_VALUE: operator*<double>:__t <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: l <- [DW_OP_LLVM_fragment 0 64] undef
	//DEBUG_VALUE: l <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	51 446 11                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:446:11
	fmul	v2.2d, v2.2d, v18.d[0]
.Ltmp15636:
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 0 64] undef
.LBB147_22:                             //   in Loop: Header=BB147_23 Depth=1
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 80 0                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:80:0
	ext	v2.16b, v2.16b, v2.16b, #8
.Ltmp15637:
	//DEBUG_VALUE: imag:this <- undef
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	123 81 30                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:81:30
	fsub	v3.2d, v1.2d, v2.2d
	fadd	v1.2d, v1.2d, v2.2d
	mov	v3.d[1], v1.d[1]
.Ltmp15638:
	//DEBUG_VALUE: real:this <- undef
	//DEBUG_VALUE: imag:this <- undef
	.loc	123 81 20 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:81:20
	str	q3, [x20, x8, lsl #4]
.Ltmp15639:
	.loc	123 77 33 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:77:33
	add	x8, x8, #1
.Ltmp15640:
	//DEBUG_VALUE: i <- $x8
	.loc	123 77 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:77:9
	cmp	x22, x8
	b.eq	.LBB147_27
.Ltmp15641:
.LBB147_23:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- $x8
	.loc	123 79 0 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:79:0
	ldr	q1, [x26, x8, lsl #4]
	.loc	123 79 29 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:79:29
	fcmp	d18, d0
	b.ne	.LBB147_21
.Ltmp15642:
// %bb.24:                              //   in Loop: Header=BB147_23 Depth=1
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: l <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: l <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	123 80 46 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:80:46
	ldr	q2, [x25, x8, lsl #4]
.Ltmp15643:
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: r <- [DW_OP_LLVM_fragment 0 64] undef
	.loc	123 0 46 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:46
	b	.LBB147_22
.Ltmp15644:
.LBB147_25:
	//DEBUG_VALUE: inverse:rmax <- 0.000000e+00
	//DEBUG_VALUE: inverse:lmax <- 0.000000e+00
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 83 18 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:83:18
	mov	x0, x24
	mov	x1, x20
	mov	x2, x23
	mov	x3, x22
	mov	w4, #1                          // =0x1
	bl	_ZNK7dsp_lab7runtime17PreparedRadix2FFTILm8192EdE9runPrefixEPNSt3__17complexIdEEmmb
.Ltmp15645:
	.loc	123 83 12 is_stmt 0             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:83:12
	tbz	w0, #0, .LBB147_37
.Ltmp15646:
.LBB147_26:
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 12                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:12
	mov	w0, #1                          // =0x1
	//DEBUG_VALUE: i <- 0
	b	.LBB147_38
.Ltmp15647:
.LBB147_27:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 83 18                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:83:18
	mov	x0, x24
	mov	x1, x20
	mov	x2, x23
	mov	x3, x22
	mov	w4, #1                          // =0x1
	bl	_ZNK7dsp_lab7runtime17PreparedRadix2FFTILm8192EdE9runPrefixEPNSt3__17complexIdEEmmb
.Ltmp15648:
	.loc	123 83 12                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:83:12
	tbz	w0, #0, .LBB147_37
.Ltmp15649:
// %bb.28:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- 0
	.loc	123 84 9 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:84:9
	cbz	x22, .LBB147_26
.Ltmp15650:
// %bb.29:
	//DEBUG_VALUE: i <- 0
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	mov	x9, #9218868437227405311        // =0x7fefffffffffffff
	.loc	123 84 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:84:9
	add	x8, x20, #8
	mov	x10, x22
	mov	w0, wzr
	fmov	d0, x9
	mov	x9, #9218868437227405312        // =0x7ff0000000000000
.Ltmp15651:
.LBB147_30:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_stack_value] undef
	.loc	123 85 31 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:85:31
	ldur	d1, [x8, #-8]
.Ltmp15652:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d1
	//DEBUG_VALUE: finiteBounded:limit <- 1.797693e+308
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 0 64] $d1
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	.loc	111 50 10                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/__math/traits.h:50:10
	fabs	d1, d1
.Ltmp15653:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	.loc	123 85 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:85:16
	fcmp	d1, d0
.Ltmp15654:
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x10
	.loc	123 0 16 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:16
	b.hi	.LBB147_38
.Ltmp15655:
// %bb.31:                              //   in Loop: Header=BB147_30 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] undef
	//DEBUG_VALUE: isfinite<double, 0>:__x <- undef
	fmov	d2, x9
	.loc	123 85 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:85:16
	fcmp	d1, d2
	b.eq	.LBB147_38
	b.vs	.LBB147_38
.Ltmp15656:
// %bb.32:                              //   in Loop: Header=BB147_30 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 16                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:16
	ldr	d1, [x8]
.Ltmp15657:
	//DEBUG_VALUE: isfinite<double, 0>:__x <- $d1
	//DEBUG_VALUE: finiteBounded:v <- [DW_OP_LLVM_fragment 64 64] $d1
	fmov	d2, x9
	fabs	d1, d1
.Ltmp15658:
	.loc	123 85 16                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:85:16
	fcmp	d1, d2
	b.eq	.LBB147_38
	b.vs	.LBB147_38
.Ltmp15659:
// %bb.33:                              //   in Loop: Header=BB147_30 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	fcmp	d1, d0
	b.hi	.LBB147_38
.Ltmp15660:
// %bb.34:                              //   in Loop: Header=BB147_30 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 1, DW_OP_stack_value] $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 0, DW_OP_minus, DW_OP_consts 18446744073709551615, DW_OP_div, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] undef
	.loc	123 84 30 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:84:30
	subs	x10, x10, #1
	add	x8, x8, #16
.Ltmp15661:
	.loc	123 84 9 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:84:9
	b.ne	.LBB147_30
.Ltmp15662:
// %bb.35:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 87 9 is_stmt 1              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	and	x8, x22, #0x3
	cmp	x22, #4
	b.hs	.LBB147_39
.Ltmp15663:
// %bb.36:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	mov	x9, xzr
	b	.LBB147_58
.Ltmp15664:
.LBB147_37:
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	mov	w0, wzr
.Ltmp15665:
.LBB147_38:
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 92 5 epilogue_begin is_stmt 1 // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:92:5
	ldp	x20, x19, [sp, #112]            // 16-byte Folded Reload
.Ltmp15666:
	//DEBUG_VALUE: inverse:work <- [DW_OP_LLVM_entry_value 1] $x6
	//DEBUG_VALUE: inverse:outRight <- [DW_OP_LLVM_entry_value 1] $x5
	ldp	x22, x21, [sp, #96]             // 16-byte Folded Reload
.Ltmp15667:
	//DEBUG_VALUE: inverse:outLeft <- [DW_OP_LLVM_entry_value 1] $x4
	ldp	x24, x23, [sp, #80]             // 16-byte Folded Reload
.Ltmp15668:
	//DEBUG_VALUE: inverse:plan <- [DW_OP_LLVM_entry_value 1] $x0
	//DEBUG_VALUE: inverse:workAvailable <- [DW_OP_LLVM_entry_value 1] $x7
	ldp	x26, x25, [sp, #64]             // 16-byte Folded Reload
.Ltmp15669:
	//DEBUG_VALUE: inverse:left <- [DW_OP_LLVM_entry_value 1] $x1
	//DEBUG_VALUE: inverse:right <- [DW_OP_LLVM_entry_value 1] $x2
	ldp	d9, d8, [sp, #40]               // 16-byte Folded Reload
.Ltmp15670:
	ldr	x30, [sp, #56]                  // 8-byte Folded Reload
	ldr	d10, [sp, #32]                  // 8-byte Folded Reload
	add	sp, sp, #128
	.cfi_def_cfa_offset 0
	.cfi_restore w19
	.cfi_restore w20
	.cfi_restore w21
	.cfi_restore w22
	.cfi_restore w23
	.cfi_restore w24
	.cfi_restore w25
	.cfi_restore w26
	.cfi_restore w30
	.cfi_restore b8
	.cfi_restore b9
	.cfi_restore b10
	ret
.Ltmp15671:
.LBB147_39:
	.cfi_restore_state
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	and	x11, x22, #0xfffffffffffffffc
	mov	x9, xzr
	add	x10, x21, #32
	neg	x11, x11
	add	x12, x20, #32
	add	x13, x19, #32
	b	.LBB147_41
.Ltmp15672:
.LBB147_40:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	str	d0, [x13, #16]
.Ltmp15673:
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	sub	x9, x9, #4
.Ltmp15674:
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	str	xzr, [x13, #24]
.Ltmp15675:
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 4, DW_OP_plus, DW_OP_stack_value] $x9
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	add	x10, x10, #64
	add	x12, x12, #64
	add	x13, x13, #64
	cmp	x11, x9
	b.eq	.LBB147_57
.Ltmp15676:
.LBB147_41:                             // =>This Inner Loop Header: Depth=1
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_stack_value] $x9
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	movi	d1, #0000000000000000
	movi	d0, #0000000000000000
.Ltmp15677:
	.loc	123 88 25 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
	b.eq	.LBB147_43
.Ltmp15678:
// %bb.42:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d0, [x12, #-32]
.Ltmp15679:
.LBB147_43:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	stur	d0, [x10, #-32]
	stur	xzr, [x10, #-24]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_45
.Ltmp15680:
// %bb.44:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 1, DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	ldur	d1, [x12, #-24]
.Ltmp15681:
.LBB147_45:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	51 0 72 is_stmt 0               // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:0:72
	movi	d0, #0000000000000000
.Ltmp15682:
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x9
	movi	d2, #0000000000000000
	.loc	123 88 25 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	stur	d1, [x13, #-32]
	stur	xzr, [x13, #-24]
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	b.eq	.LBB147_47
.Ltmp15683:
// %bb.46:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 16, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldur	d2, [x12, #-16]
.Ltmp15684:
.LBB147_47:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	stur	d2, [x10, #-16]
	stur	xzr, [x10, #-8]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_49
.Ltmp15685:
// %bb.48:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 1, DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_plus, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	ldur	d0, [x12, #-8]
.Ltmp15686:
.LBB147_49:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 1, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	51 0 72 is_stmt 0               // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:0:72
	movi	d1, #0000000000000000
.Ltmp15687:
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_plus, DW_OP_stack_value] $x9
	movi	d2, #0000000000000000
	.loc	123 88 25 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	stur	d0, [x13, #-16]
	stur	xzr, [x13, #-8]
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	b.eq	.LBB147_51
.Ltmp15688:
// %bb.50:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 32, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d2, [x12]
.Ltmp15689:
.LBB147_51:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	str	d2, [x10]
	str	xzr, [x10, #8]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_53
.Ltmp15690:
// %bb.52:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 1, DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_plus, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	ldr	d1, [x12, #8]
.Ltmp15691:
.LBB147_53:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 2, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	51 0 72 is_stmt 0               // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:0:72
	movi	d0, #0000000000000000
.Ltmp15692:
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_plus, DW_OP_stack_value] $x9
	movi	d2, #0000000000000000
	.loc	123 88 25 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	str	d1, [x13]
	str	xzr, [x13, #8]
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	b.eq	.LBB147_55
.Ltmp15693:
// %bb.54:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 64, DW_OP_mul, DW_OP_consts 48, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 425 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d2, [x12, #16]
.Ltmp15694:
.LBB147_55:                             //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	str	d2, [x10, #16]
	str	xzr, [x10, #24]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_40
.Ltmp15695:
// %bb.56:                              //   in Loop: Header=BB147_41 Depth=1
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 1, DW_OP_LLVM_arg 0, DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 3, DW_OP_plus, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x9, $x20
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	ldr	d0, [x12, #24]
	b	.LBB147_40
.Ltmp15696:
.LBB147_57:
	//DEBUG_VALUE: i <- [DW_OP_consts 18446744073709551612, DW_OP_div, DW_OP_consts 4, DW_OP_mul, DW_OP_consts 4, DW_OP_plus, DW_OP_stack_value] $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	neg	x9, x9
.Ltmp15697:
.LBB147_58:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	cbz	x8, .LBB147_26
.Ltmp15698:
// %bb.59:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: i <- $x9
	.loc	123 0 25 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:25
	movi	d0, #0000000000000000
	movi	d1, #0000000000000000
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
	b.eq	.LBB147_61
.Ltmp15699:
// %bb.60:
	//DEBUG_VALUE: i <- $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 36                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:36
	lsl	x10, x9, #4
.Ltmp15700:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x20, $x10
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x20, x10]
.Ltmp15701:
.LBB147_61:
	//DEBUG_VALUE: i <- $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:13
	add	x10, x21, x9, lsl #4
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	str	d1, [x10]
	str	xzr, [x10, #8]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_63
.Ltmp15702:
// %bb.62:
	//DEBUG_VALUE: i <- $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x20, $x9
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	add	x10, x20, x9, lsl #4
	ldr	d0, [x10, #8]
.Ltmp15703:
.LBB147_63:
	//DEBUG_VALUE: i <- $x9
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:13
	add	x10, x19, x9, lsl #4
.Ltmp15704:
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	cmp	x8, #1
.Ltmp15705:
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	str	d0, [x10]
	str	xzr, [x10, #8]
.Ltmp15706:
	//DEBUG_VALUE: i <- undef
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	b.eq	.LBB147_26
.Ltmp15707:
// %bb.64:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	movi	d0, #0000000000000000
	movi	d1, #0000000000000000
.Ltmp15708:
	.loc	123 88 25 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
.Ltmp15709:
	.loc	123 0 0 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:0
	add	x10, x9, #1
.Ltmp15710:
	//DEBUG_VALUE: i <- $x10
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	b.eq	.LBB147_66
.Ltmp15711:
// %bb.65:
	//DEBUG_VALUE: i <- $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 36                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:36
	lsl	x11, x10, #4
.Ltmp15712:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x20, $x11
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x20, x11]
.Ltmp15713:
.LBB147_66:
	//DEBUG_VALUE: i <- $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:13
	add	x11, x21, x10, lsl #4
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	str	d1, [x11]
	str	xzr, [x11, #8]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_68
.Ltmp15714:
// %bb.67:
	//DEBUG_VALUE: i <- $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x20, $x10
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	add	x11, x20, x10, lsl #4
	ldr	d0, [x11, #8]
.Ltmp15715:
.LBB147_68:
	//DEBUG_VALUE: i <- $x10
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:13
	add	x10, x19, x10, lsl #4
.Ltmp15716:
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	cmp	x8, #2
.Ltmp15717:
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	str	d0, [x10]
	str	xzr, [x10, #8]
.Ltmp15718:
	//DEBUG_VALUE: i <- undef
	.loc	123 87 9                        // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:87:9
	b.eq	.LBB147_26
.Ltmp15719:
// %bb.69:
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 0 9 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:9
	movi	d0, #0000000000000000
	movi	d1, #0000000000000000
.Ltmp15720:
	.loc	123 88 25 is_stmt 1             // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	fcmp	d10, #0.0
.Ltmp15721:
	.loc	123 0 0 is_stmt 0               // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:0
	add	x8, x9, #2
.Ltmp15722:
	//DEBUG_VALUE: i <- $x8
	.loc	123 88 25                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:25
	b.eq	.LBB147_71
.Ltmp15723:
// %bb.70:
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 36                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:36
	lsl	x9, x8, #4
.Ltmp15724:
	//DEBUG_VALUE: real:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_plus, DW_OP_stack_value] $x20, $x9
	.loc	51 425 72 is_stmt 1             // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:425:72
	ldr	d1, [x20, x9]
.Ltmp15725:
.LBB147_71:
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 88 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:13
	add	x9, x21, x8, lsl #4
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	fcmp	d9, #0.0
	.loc	123 88 23                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:88:23
	str	d1, [x9]
	str	xzr, [x9, #8]
	.loc	123 89 26                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:26
	b.eq	.LBB147_73
.Ltmp15726:
// %bb.72:
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	//DEBUG_VALUE: imag:this <- [DW_OP_LLVM_arg 0, DW_OP_LLVM_arg 1, DW_OP_constu 16, DW_OP_mul, DW_OP_plus, DW_OP_stack_value] $x20, $x8
	.loc	51 426 72                       // /private/tmp/voxshift-interleave30-published-env/lib/python3.13/site-packages/ziglang/lib/libcxx/include/complex:426:72
	add	x9, x20, x8, lsl #4
	ldr	d0, [x9, #8]
.Ltmp15727:
.LBB147_73:
	//DEBUG_VALUE: i <- $x8
	//DEBUG_VALUE: inverse:rmax <- $d9
	//DEBUG_VALUE: inverse:lmax <- $d10
	//DEBUG_VALUE: inverse:available <- [DW_OP_LLVM_entry_value 1] $x3
	//DEBUG_VALUE: inverse:plan <- $x24
	//DEBUG_VALUE: inverse:left <- $x26
	//DEBUG_VALUE: inverse:right <- $x25
	//DEBUG_VALUE: inverse:outLeft <- $x21
	//DEBUG_VALUE: inverse:outRight <- $x19
	//DEBUG_VALUE: inverse:work <- $x20
	//DEBUG_VALUE: inverse:workAvailable <- $x23
	//DEBUG_VALUE: inverse:maximumMagnitudeRatio <- $d8
	//DEBUG_VALUE: inverse:inputScale <- [DW_OP_plus_uconst 16] [$sp+0]
	//DEBUG_VALUE: inverse:n <- [DW_OP_plus_uconst 128] [$sp+0]
	.loc	123 89 13                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:13
	add	x8, x19, x8, lsl #4
.Ltmp15728:
	.loc	123 0 13 is_stmt 0              // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:0:13
	mov	w0, #1                          // =0x1
.Ltmp15729:
	//DEBUG_VALUE: i <- [DW_OP_plus_uconst 3, DW_OP_stack_value] undef
	.loc	123 89 24                       // /private/tmp/voxshift-opt40-mirror/src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp:89:24
	str	d0, [x8]
	str	xzr, [x8, #8]
	b	.LBB147_38
.Ltmp15730:
.Lfunc_end147:
	.size	_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7inverseERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmdd, .Lfunc_end147-_ZN7dsp_lab7runtime13PairedRealFFTILm8192EdE7inverseERKNS0_17PreparedRadix2FFTILm8192EdEEPKNSt3__17complexIdEESB_mPS9_SC_SC_mmdd

