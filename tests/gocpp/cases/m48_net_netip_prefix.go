// contributor: zenobiatranoss
package main

import (
	"fmt"
	"net/netip"
)

func main() {
	p, err := netip.ParsePrefix("192.0.2.0/24")
	fmt.Println(err == nil, p.String(), p.IsValid(), p.Addr().String(), p.Bits())
	fmt.Println(p.Contains(netip.MustParseAddr("192.0.2.5")))
	fmt.Println(p.Contains(netip.MustParseAddr("192.0.3.1")))
	fmt.Println(p.IsSingleIP())
	p2 := netip.PrefixFrom(netip.MustParseAddr("192.0.2.1"), 24)
	fmt.Println(p2.String(), p2.Masked().String(), p2.Addr().String(), p2.Bits())
	fmt.Println(p2.Contains(netip.MustParseAddr("192.0.2.9")))
	fmt.Println(netip.MustParsePrefix("2001:db8::/32").Contains(netip.MustParseAddr("2001:db8::1")))
	fmt.Println(netip.MustParsePrefix("::/0").Contains(netip.MustParseAddr("1.2.3.4")))
	fmt.Println(netip.MustParsePrefix("0.0.0.0/0").Contains(netip.MustParseAddr("1.2.3.4")))
	fmt.Println(netip.MustParsePrefix("10.0.0.1/32").IsSingleIP())
	var z netip.Prefix
	fmt.Println(z.IsValid(), z.String(), z.Bits())
	fmt.Println(p.Overlaps(netip.MustParsePrefix("192.0.2.128/25")))
	fmt.Println(p.Overlaps(netip.MustParsePrefix("192.0.3.0/24")))
	p3, err := netip.ParsePrefix("192.0.2.1/24")
	fmt.Println(err == nil, p3.String(), p3.Addr().String(), p3.Masked().String())
	p4 := netip.PrefixFrom(netip.MustParseAddr("192.0.2.1"), -1)
	fmt.Println(p4.IsValid(), p4.Bits(), p4.String())
	p5 := netip.PrefixFrom(netip.MustParseAddr("192.0.2.1"), 33)
	fmt.Println(p5.IsValid(), p5.Bits(), p5.String())
	var za netip.Addr
	p6 := netip.PrefixFrom(za, 0)
	fmt.Println(p6.IsValid(), p6.String())
	p7 := netip.PrefixFrom(netip.MustParseAddr("::1"), 129)
	fmt.Println(p7.IsValid(), p7.Bits(), p7.String())
	fmt.Println(netip.MustParsePrefix("::ffff:1.2.3.0/120").Contains(netip.MustParseAddr("::ffff:1.2.3.5")))
	fmt.Println(netip.MustParsePrefix("::ffff:1.2.3.0/120").Contains(netip.MustParseAddr("1.2.3.5")))
	fmt.Println(netip.MustParsePrefix("1.2.3.0/24") == netip.MustParsePrefix("1.2.3.0/24"))
	fmt.Println(netip.MustParsePrefix("1.2.3.0/24") == netip.MustParsePrefix("1.2.3.0/25"))
	mp := netip.MustParsePrefix("::ffff:1.2.3.4/96")
	fmt.Println(mp.String(), mp.Addr().String(), mp.Bits(), mp.Masked().String())
}
