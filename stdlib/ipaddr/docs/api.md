# ipaddr

pure-virex ipv4 address values and cidr prefixes. import with
`--include stdlib/ipaddr/src` and `import "ipaddr.vx";`.

an address is four octets stored as numbers. cidr helpers pack it into one
32 bit integer, apply a prefix mask, then unpack it again.

## functions

- `ip_parse(text)` returns an address or `null` when any octet is invalid.
- `ip_to_string(ip)` formats four dotted octets.
- `ip_value(ip)` and `ip_from_value(value)` convert to and from the packed form.
- `ip_mask(prefix)` returns the network mask, or `-1` for an invalid prefix.
- `ip_network(ip, prefix)` and `ip_broadcast(ip, prefix)` return boundary addresses.
- `ip_contains(network, prefix, address)` checks cidr membership.
- `ip_is_private(ip)` checks `10/8`, `127/8`, `172.16/12` and `192.168/16`.

## limits

this module is ipv4 only and does not parse cidr strings like `10.0.0.0/8`.
prefix zero and prefix 32 are both supported.
