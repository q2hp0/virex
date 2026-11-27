# emacs

## install

add `editors/emacs/virex-mode.el` to your load path and require it:

```elisp
(add-to-list 'load-path "/path/to/virex/editors/emacs")
(require 'virex-mode)
```

`.vx` files are associated with `virex-mode` automatically.

## lsp

### eglot (emacs 29+)

`virex-mode` registers `virex lsp` with eglot when eglot is loaded. enable it in a buffer:

```elisp
(add-hook 'virex-mode-hook #'eglot-ensure)
```

### lsp-mode

```elisp
(with-eval-after-load 'lsp-mode
  (add-to-list 'lsp-language-id-configuration '(virex-mode . "virex"))
  (lsp-register-client
   (make-lsp-client
    :new-connection (lsp-stdio-connection '("virex" "lsp"))
    :activation-fn (lsp-activate-on "virex")
    :server-id 'virex-lsp)))
```
