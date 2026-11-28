// contributor: zenobiatranoss
package main

import (
	"fmt"
	"net/netip"
)

func main() {
	ip4, err := netip.ParseAddr("192.0.2.1")
	fmt.Println(err == nil, ip4.String(), ip4.Is4(), ip4.Is6(), ip4.IsValid(), ip4.BitLen())
	ip6 := netip.MustParseAddr("2001:db8::1")
	fmt.Println(ip6.String(), ip6.Is4(), ip6.Is6(), ip6.IsValid(), ip6.BitLen())
	uns4 := netip.IPv4Unspecified()
	uns6 := netip.IPv6Unspecified()
	fmt.Println(uns4.String(), uns4.IsUnspecified(), uns4.IsValid())
	fmt.Println(uns6.String(), uns6.IsUnspecified(), uns6.IsValid())
	lo := netip.MustParseAddr("127.0.0.1")
	fmt.Println(lo.IsLoopback(), lo.IsPrivate(), lo.IsGlobalUnicast())
	priv := netip.MustParseAddr("10.1.2.3")
	fmt.Println(priv.IsPrivate(), priv.IsGlobalUnicast())
	ll := netip.MustParseAddr("169.254.1.2")
	fmt.Println(ll.IsLinkLocalUnicast(), ll.IsGlobalUnicast())
	mc := netip.MustParseAddr("224.0.0.1")
	fmt.Println(mc.IsMulticast(), mc.IsLinkLocalMulticast())
	mc6 := netip.MustParseAddr("ff02::1")
	fmt.Println(mc6.IsMulticast(), mc6.IsLinkLocalMulticast())
	v4in6 := netip.MustParseAddr("::ffff:192.0.2.1")
	fmt.Println(v4in6.String(), v4in6.Is4(), v4in6.Is6(), v4in6.Is4In6())
	fmt.Println(v4in6.Unmap().String(), v4in6.Unmap().Is4())
	a4 := ip4.As4()
	fmt.Println(a4[0], a4[1], a4[2], a4[3])
	s := ip4.AsSlice()
	fmt.Println(len(s), s[0], s[3])
	ip2 := netip.MustParseAddr("192.0.2.2")
	fmt.Println(ip4.Compare(ip2) < 0, ip4.Less(ip2), ip4.Compare(ip4) == 0)
	fmt.Println(ip4 == netip.MustParseAddr("192.0.2.1"))
	p, err := netip.ParseAddrPort("127.0.0.1:80")
	fmt.Println(err == nil, p.IsValid(), p.Addr().String(), p.Port(), p.String())
	p6, err := netip.ParseAddrPort("[2001:db8::1]:443")
	fmt.Println(err == nil, p6.Addr().String(), p6.Port(), p6.String())
	pz := netip.MustParseAddr("fe80::1%eth0")
	fmt.Println(pz.String(), pz.Zone(), pz.WithZone("lo0").String(), pz.WithZone("").String())
	fmt.Println(netip.IPv6Loopback().String())
}
