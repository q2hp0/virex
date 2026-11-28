// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math"
	"math/bits"
)

func main() {
	// constants: the float constants print with their shortest form and the
	// integer limits print exactly.
	fmt.Println("pi:", math.Pi, "e:", math.E)
	fmt.Println("phi:", math.Phi, "sqrt2:", math.Sqrt2, "sqrtphi:", math.SqrtPhi)
	fmt.Println("ln2:", math.Ln2, "log2e:", math.Log2E, "ln10:", math.Ln10,
		"log10e:", math.Log10E)
	fmt.Println("maxf32:", math.MaxFloat32, "minf32:", math.SmallestNonzeroFloat32)
	fmt.Println("maxf64:", math.MaxFloat64, "minf64:", math.SmallestNonzeroFloat64)
	fmt.Println("int:", math.MaxInt, math.MinInt, math.MaxInt8, math.MinInt8,
		math.MaxInt16, math.MinInt16, math.MaxInt32, math.MinInt32)
	fmt.Println("int64:", math.MaxInt64, math.MinInt64)
	fmt.Println("uint:", uint64(math.MaxUint), math.MaxUint8, math.MaxUint16,
		math.MaxUint32, uint64(math.MaxUint64))

	// unary functions are checked to six decimals so a one ulp difference in
	// the platform libm does not make the differential test flaky.
	xs := []float64{0.5, 1.5, 2.25, 10}
	for _, x := range xs {
		fmt.Printf("x=%v sqrt=%.6f cbrt=%.6f exp=%.6f exp2=%.6f expm1=%.6f\n",
			x, math.Sqrt(x), math.Cbrt(x), math.Exp(x), math.Exp2(x),
			math.Expm1(x))
		fmt.Printf("  log=%.6f log2=%.6f log10=%.6f log1p=%.6f\n",
			math.Log(x), math.Log2(x), math.Log10(x), math.Log1p(x))
		fmt.Printf("  sin=%.6f cos=%.6f tan=%.6f\n",
			math.Sin(x), math.Cos(x), math.Tan(x))
		fmt.Printf("  floor=%.1f ceil=%.1f trunc=%.1f round=%.1f rte=%.1f\n",
			math.Floor(x), math.Ceil(x), math.Trunc(x), math.Round(x),
			math.RoundToEven(x))
		fmt.Printf("  sinh=%.6f cosh=%.6f tanh=%.6f\n",
			math.Sinh(x), math.Cosh(x), math.Tanh(x))
	}
	fmt.Printf("atan2=%.6f asin=%.6f acos=%.6f atan=%.6f\n",
		math.Atan2(1, 2), math.Asin(0.5), math.Acos(0.5), math.Atan(0.5))
	fmt.Printf("asinh=%.6f acosh=%.6f atanh=%.6f\n",
		math.Asinh(2), math.Acosh(2), math.Atanh(0.5))
	fmt.Printf("pow=%.6f mod=%.6f rem=%.6f hypot=%.6f\n",
		math.Pow(2, 10), math.Mod(7.5, 2), math.Remainder(7.5, 2),
		math.Hypot(3, 4))
	fmt.Printf("copysign=%.1f dim=%.1f max=%.1f min=%.1f\n",
		math.Copysign(3, -1), math.Dim(7, 2), math.Max(3, 5), math.Min(3, 5))
	fmt.Printf("gamma=%.6f erf=%.6f erfc=%.6f\n",
		math.Gamma(5), math.Erf(0.5), math.Erfc(0.5))
	fmt.Printf("j0=%.6f j1=%.6f y0=%.6f y1=%.6f\n",
		math.J0(2), math.J1(2), math.Y0(2), math.Y1(2))
	fmt.Printf("pow10=%v %v %v\n", math.Pow10(0), math.Pow10(3), math.Pow10(-3))

	// special values.
	inf := math.Inf(1)
	ninf := math.Inf(-1)
	nan := math.NaN()
	fmt.Println("inf:", inf, ninf)
	fmt.Println("isinf:", math.IsInf(inf, 0), math.IsInf(inf, 1),
		math.IsInf(ninf, -1), math.IsInf(1, 0))
	fmt.Println("isnan:", math.IsNaN(nan), math.IsNaN(1))
	fmt.Println("signbit:", math.Signbit(-0.0), math.Signbit(0.0),
		math.Signbit(-2.5))
	fmt.Println("minmax nan:", math.IsNaN(math.Min(nan, 1)),
		math.IsNaN(math.Max(1, nan)), math.IsNaN(math.Dim(nan, 1)))
	fmt.Println("signed zero:", math.Signbit(math.Min(0, -0.0)),
		math.Signbit(math.Max(0, -0.0)))

	ip, fp := math.Modf(-3.75)
	fmt.Println("modf:", ip, fp)
	ip, fp = math.Modf(inf)
	fmt.Println("modf inf:", ip, math.IsNaN(fp))
	frac, ex := math.Frexp(8)
	fmt.Println("frexp:", frac, ex)
	frac, ex = math.Frexp(0)
	fmt.Println("frexp zero:", frac, ex)
	fmt.Println("ldexp:", math.Ldexp(0.5, 4), math.Ldexp(1, -3))

	fmt.Println("f32bits:", math.Float32bits(1.5),
		math.Float32frombits(math.Float32bits(2.5)))
	fmt.Println("f64bits:", math.Float64bits(1.5),
		math.Float64frombits(math.Float64bits(2.5)))

	// math/bits.
	fmt.Println("uintsize:", bits.UintSize)
	fmt.Println("leading:", bits.LeadingZeros8(1), bits.LeadingZeros16(1),
		bits.LeadingZeros32(1), bits.LeadingZeros64(1),
		bits.LeadingZeros64(0))
	fmt.Println("trailing:", bits.TrailingZeros8(8), bits.TrailingZeros16(16),
		bits.TrailingZeros32(32), bits.TrailingZeros64(64),
		bits.TrailingZeros64(0))
	fmt.Println("ones:", bits.OnesCount8(255), bits.OnesCount16(0xffff),
		bits.OnesCount32(0xffffffff), bits.OnesCount64(0xffffffffffffffff))
	fmt.Println("len:", bits.Len8(255), bits.Len16(1), bits.Len32(0),
		bits.Len64(1), bits.Len(0x10))
	fmt.Println("reverse:", bits.Reverse8(1), bits.Reverse16(1),
		bits.Reverse32(1), bits.Reverse64(1))
	fmt.Println("revbytes:", bits.ReverseBytes16(0x1234),
		bits.ReverseBytes32(0x12345678),
		bits.ReverseBytes64(0x123456789abcdef0))
	fmt.Println("rotate:", bits.RotateLeft8(0x81, 1), bits.RotateLeft16(0x8001, 1),
		bits.RotateLeft32(0x80000001, 1), bits.RotateLeft64(0x8000000000000001, 1))

	lo, hi := bits.Mul32(0xffffffff, 0xffffffff)
	fmt.Println("mul32:", hi, lo)
	h, l := bits.Mul64(0xffffffffffffffff, 2)
	fmt.Println("mul64:", h, l)

	s, c := bits.Add32(0xffffffff, 1, 0)
	fmt.Println("add32:", s, c)
	s64, c64 := bits.Add64(0xffffffffffffffff, 0, 1)
	fmt.Println("add64:", s64, c64)
	d, b := bits.Sub32(0, 1, 0)
	fmt.Println("sub32:", d, b)
	d64, b64 := bits.Sub64(0, 0, 1)
	fmt.Println("sub64:", d64, b64)

	q, r := bits.Div32(1, 0, 2)
	fmt.Println("div32:", q, r)
	q64, r64 := bits.Div64(1, 0, 2)
	fmt.Println("div64:", q64, r64)
	fmt.Println("rem32:", bits.Rem32(1, 5, 3), "rem64:", bits.Rem64(1, 5, 3))
}
