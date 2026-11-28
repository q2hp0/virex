# site

a small static site for the virex project. no framework, no package manager and
no external runtime assets: plain html, css and one short script.

## layout

```text
site/
  index.html          landing page
  docs.html           full documentation with a generated table of contents
  playground.html     local compiler playground
  assets/logo.svg     transparent green VX mark
  assets/site.css     normal dark theme
  assets/site.js      table of contents, search and active section
  assets/playground.js  playground frontend

the playground needs `tools/site_server.py`; plain static hosting is still
enough for the landing page and all documentation.
```

## view locally

anything that serves static files works:

```sh
python3 -m http.server 8080 --directory site
```

then open `http://localhost:8080/`. opening `site/index.html` directly with a
file url also works.

## checks

`tests/site/smoke.sh` is wired into ctest as `virex_site_smoke`. it checks that
the landing page and documentation share the logo, that every local asset and
link target exists, and that the documentation still covers the major topics.
