// contributor: zenobiatranoss
package main

import (
	"fmt"
	"net/url"
)

func show(label, raw string) {
	u, err := url.Parse(raw)
	if err != nil {
		fmt.Printf("%s err=%v\n", label, err)
		return
	}
	user := "nil"
	if u.User != nil {
		pw, ok := u.User.Password()
		user = u.User.Username() + "|" + pw + "|" + fmt.Sprint(ok)
	}
	fmt.Printf("%s s=%q o=%q u=%s h=%q p=%q rp=%q oh=%v fq=%v rq=%q f=%q rf=%q\n",
		label, u.Scheme, u.Opaque, user, u.Host, u.Path, u.RawPath,
		u.OmitHost, u.ForceQuery, u.RawQuery, u.Fragment, u.RawFragment)
	fmt.Printf("  str=%q ep=%q ef=%q ru=%q hn=%q port=%q abs=%v red=%q\n",
		u.String(), u.EscapedPath(), u.EscapedFragment(), u.RequestURI(),
		u.Hostname(), u.Port(), u.IsAbs(), u.Redacted())
}

func main() {
	raws := []string{
		"", "*", "http://example.com", "http://example.com/",
		"http://example.com/path?q=1#frag",
		"https://user:pass@example.com:8080/a/b?x=y&z=w#f",
		"http://user@example.com/", "http://:pass@example.com/",
		"http://user:@example.com/", "mailto:foo@example.com",
		"mailto:foo@example.com?subject=hi", "//example.com/path",
		"/a/b/c", "a/b/c", "../a", "?x=1", "#frag", "a#b#c",
		"http://[::1]:80/x", "http://[fe80::1%25en0]/x",
		"http://[::1", "http://[::1]:x/", "http://host:bad/",
		"HTTP://EXAMPLE.COM/Path", "http://example.com/%47%6f%2f",
		"http://example.com/a%2fb", "http://example.com/%zz",
		"http://example.com/%2", "http://exa mple.com/",
		"http://example.com/a b", "http://example.com/?a=b c",
		"http://example.com/a+b?c+d=e+f", "http://example.com/?q=%26%3D",
		"http:///path", "http:/path", "http:path", "http:", ":", ":x",
		"1http://x", "cache_object:foo/bar", "http://user:p@ss@host/",
		"http://user%40name:pa%20ss@host/", "http://host/?",
		"http://host/?#", "http://host/a?b?c", "a:b", "a:b/c", "a/b:c",
		"http://example.com/very/long/path/../x/./y//z",
		"http://example.com/%2e%2e/x", "http://example.com/x/",
		"http://example.com/x//", "//", "///x", "http://example.com/%ff",
		"http://example.com/%c3%28", "http://ex%41mple.com/",
	}
	for _, raw := range raws {
		show("u", raw)
	}

	for _, s := range []string{"", "abc", "a b", "a+b", "a/b", "a?b",
		"a&b", "a=b", "a:b", "a@b", "a%b", "a#b", "a!b", "a(b)", "a*b",
		"a'b", "a,b", "a;b", "a$b", "~._-", "hello world!", "100%", "%41"} {
		fmt.Printf("esc %q -> %q %q\n", s, url.QueryEscape(s),
			url.PathEscape(s))
	}
	for _, s := range []string{"", "abc", "a+b", "a%20b", "a%2Fb",
		"a%2fb", "%41%42", "%zz", "%", "%2", "%25", "%2541", "a%00b",
		"a%ffb", "a%c3%28", "a+b%2Bc", "%%41"} {
		qe, qerr := url.QueryUnescape(s)
		pe, perr := url.PathUnescape(s)
		fmt.Printf("un %q -> %q %v %q %v\n", s, qe, qerr, pe, perr)
	}

	for _, s := range []string{"", "a=1", "a=1&b=2", "a=1&a=2", "a",
		"=x", "a=", "a=b=c", "a+b=c+d", "a%20b=c%20d", "a;b=c",
		"a=1&b;c=2", "%zz=1", "a=%zz", "&&a=1&&", "x=%26%3D"} {
		v, err := url.ParseQuery(s)
		fmt.Printf("pq %q -> %q %v\n", s, v.Encode(), err)
	}
	v := url.Values{}
	v.Set("b", "two")
	v.Add("a", "1")
	v.Add("a", "2")
	v.Add("b", "three")
	fmt.Printf("values %q %v %v %d %q\n", v.Get("a"), v.Has("a"),
		v.Has("z"), len(v), v.Encode())
	v.Del("a")
	fmt.Printf("values %q %d\n", v.Encode(), len(v))
	lit := url.Values{"k": []string{"v1", "v2"}}
	fmt.Println(lit.Encode())
	made := make(url.Values)
	made.Set("z", "9")
	made.Add("z", "10")
	fmt.Println(made.Encode())

	// Values is a map, so indexing, comma-ok reads, writes, and ranging all
	// work alongside the methods.
	lit.Add("k", "v3")
	xs := lit["k"]
	fmt.Println(len(xs), xs[0], xs[2])
	got, ok := lit["k"]
	fmt.Println(len(got), ok)
	_, missing := lit["nope"]
	fmt.Println(missing)
	lit["new"] = []string{"n1", "n2"}
	fmt.Println(lit.Encode())
	total := 0
	for _, vs := range lit {
		total += len(vs)
	}
	fmt.Println("total", total)

	base, _ := url.Parse("http://a/b/c/d;p?q")
	refs := []string{"g", "./g", "g/", "/g", "//g", "?y", "g?y", "#s",
		"g#s", "g?y#s", ";x", "g;x", "g;x?y#s", "", ".", "./", "..",
		"../", "../g", "../..", "../../", "../../g", "../../../g",
		"/./g", "/../g", "g.", ".g", "g..", "..g", "./../g", "./g/.",
		"g/./h", "g/../h", "g;x=1/./y", "g;x=1/../y", "g?y/./x",
		"g?y/../x", "g#s/./x", "g#s/../x", "http:g", "http://other/x"}
	for _, r := range refs {
		ref, err := url.Parse(r)
		if err != nil {
			fmt.Printf("res %q err=%v\n", r, err)
			continue
		}
		fmt.Printf("res %q -> %q\n", r, base.ResolveReference(ref).String())
		via, err := base.Parse(r)
		if err != nil {
			fmt.Printf("mp %q err=%v\n", r, err)
			continue
		}
		fmt.Printf("mp %q -> %q\n", r, via.String())
	}
	for _, e := range []string{"", "x", "x/y", "/x", "x/", "../x",
		"./x", "x/../y", "//x"} {
		fmt.Printf("jp %q -> %q\n", e, base.JoinPath(e).String())
	}
	fmt.Println(base.JoinPath("a", "b", "c").String())
	fmt.Println(base.JoinPath("a/", "b/").String())
	pj, err := url.JoinPath("http://a/b/c", "d", "e")
	fmt.Printf("pj %q %v\n", pj, err)
	pj, err = url.JoinPath("http://a/b/c/", "../d", "e/")
	fmt.Printf("pj %q %v\n", pj, err)
	pj, err = url.JoinPath("a/b", "c")
	fmt.Printf("pj %q %v\n", pj, err)

	u1 := url.User("name")
	u2 := url.UserPassword("name", "p@ss:word")
	_, ok1 := u1.Password()
	pw2, ok2 := u2.Password()
	fmt.Printf("user %q %q %v %q %q %v\n", u1.Username(), u1.String(),
		ok1, u2.Username(), pw2, ok2)

	for _, raw := range []string{"http://x/y?z", "http://x", "http://x?z",
		"http://x/y#f", "*", "http://x//y"} {
		u, err := url.Parse(raw)
		if err != nil {
			fmt.Printf("ru %q err=%v\n", raw, err)
			continue
		}
		fmt.Printf("ru %q -> %q\n", raw, u.RequestURI())
	}
	for _, raw := range []string{"http://x/y?z", "/a/b", "a/b", "", "*",
		"http://x", "//x/y", "http://x/%zz"} {
		u, err := url.ParseRequestURI(raw)
		if err != nil {
			fmt.Printf("pr %q err=%v\n", raw, err)
			continue
		}
		fmt.Printf("pr %q -> %q\n", raw, u.String())
	}

	// Composite literals and field assignment.
	built := url.URL{Scheme: "http", Host: "example.com", Path: "/x y"}
	fmt.Println(built.String(), built.Hostname(), built.IsAbs())
	built.Scheme = "https"
	built.RawQuery = "a=1"
	built.Fragment = "top"
	built.User = url.UserPassword("u", "p")
	fmt.Println(built.String(), built.Redacted())
	ptr := &url.URL{Scheme: "ftp", Opaque: "file"}
	fmt.Println(ptr.String())
	pos := url.URL{"ws", "", nil, "h", "/p", "", false, true, "q=1", "f", ""}
	fmt.Println(pos.String())
}
