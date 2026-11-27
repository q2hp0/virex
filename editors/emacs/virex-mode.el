;;; virex-mode.el --- major mode for virex -*- lexical-binding: t; -*-

(defvar virex-mode-syntax-table
  (let ((st (make-syntax-table)))
    (modify-syntax-entry ?/ ". 12" st)
    (modify-syntax-entry ?# "<" st)
    (modify-syntax-entry ?\n ">" st)
    (modify-syntax-entry ?\" "\"" st)
    (modify-syntax-entry ?_ "w" st)
    st)
  "syntax table for `virex-mode'.")

(defvar virex-font-lock-keywords
  `(
    ("\\<\\(if\\|else\\|for\\|while\\|do\\|match\\|case\\|default\\|return\\|break\\|continue\\|try\\|catch\\|throw\\|defer\\|in\\)\\>" . font-lock-keyword-face)
    ("\\<\\(fn\\|type\\|interface\\|let\\|var\\|import\\|implements\\|extern\\|assert\\|print\\)\\>" . font-lock-keyword-face)
    ("\\<\\(true\\|false\\)\\>" . font-lock-constant-face)
    ("\\<null\\>" . font-lock-constant-face)
    ("\\<\\(int\\|float\\|string\\|bool\\|byte\\|rune\\|any\\|void\\)\\>" . font-lock-type-face)
    ("\\<fn\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" 1 font-lock-function-name-face)
    ("\\<\\(?:type\\|interface\\)\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" 1 font-lock-type-face)
    ("\\<\\(?:let\\|var\\)\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" 1 font-lock-variable-name-face)
    ("\\<[0-9]+\\(?:\\.[0-9]+\\)?\\(?:[eE][+-]?[0-9]+\\)?\\>" . font-lock-constant-face)
    ("\\<0[xX][0-9A-Fa-f]+\\>" . font-lock-constant-face)
    ))

;;;###autoload
(define-derived-mode virex-mode prog-mode "Virex"
  "major mode for editing virex source files."
  :syntax-table virex-mode-syntax-table
  (setq-local comment-start "// ")
  (setq-local comment-end "")
  (setq-local font-lock-defaults '(virex-font-lock-keywords)))

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.vx\\'" . virex-mode))

;; eglot integration (emacs 29+)
(with-eval-after-load 'eglot
  (add-to-list 'eglot-server-programs '(virex-mode "virex" "lsp")))

(provide 'virex-mode)
;;; virex-mode.el ends here
