# url

pure-virex url values built with the existing string builtins. import with
`--include stdlib/url/src` and `import "url.vx";`.

a url is a `Url` record holding scheme, host, port, path, query and fragment
fields. the parser splits on `://`, `?` and `#`, then separates an optional port
from the authority. bracketed ipv6 hosts keep their brackets.

## functions

- `url_parse(raw)` builds a `Url` record from a string.
- `url_scheme(u)`, `url_host(u)`, `url_port(u)`, `url_path(u)`, `url_query(u)` and `url_fragment(u)` read the fields.
- `url_query_get(u, key)` returns the first matching query value or `null`.
- `url_query_keys(u)` returns the query keys in order.
- `url_to_string(u)` rebuilds the url from its fields.

## limits

this is a string-level parser, not a full rfc implementation. query and path
values stay percent encoded; use the native `url_decode` when a decoded value
is needed. an invalid port makes `int` throw during parsing, and a relative url
simply has empty scheme, host and port fields.
