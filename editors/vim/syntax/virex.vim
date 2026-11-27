" vim syntax file for virex
if exists("b:current_syntax")
  finish
endif

syn keyword virexKeyword fn type interface var import let extern if else for while do match case default return break continue try catch throw defer in implements assert print
syn keyword virexBoolean true false
syn keyword virexNull null
syn keyword virexBuiltinType int float string bool byte rune any void

syn match virexNumber "\<0[xX][0-9A-Fa-f]\+\>"
syn match virexNumber "\<[0-9]\+\.[0-9]\+\([eE][+-]\?[0-9]\+\)\?\>"
syn match virexNumber "\<[0-9]\+[eE][+-]\?[0-9]\+\>"
syn match virexNumber "\<[0-9]\+\>"

syn region virexString start=/"/ skip=/\\./ end=/"/ contains=virexEscape
syn match virexEscape "\\[nrt0\\\"']" contained
syn match virexEscape "\\x[0-9A-Fa-f]\{2}" contained

syn match virexComment "//.*$"
syn match virexComment "#.*$"

syn match virexFunction "\<[A-Za-z_][A-Za-z0-9_]*\>\s*("me=e-1

hi def link virexKeyword Keyword
hi def link virexBoolean Boolean
hi def link virexNull Constant
hi def link virexBuiltinType Type
hi def link virexNumber Number
hi def link virexString String
hi def link virexEscape SpecialChar
hi def link virexComment Comment
hi def link virexFunction Function

let b:current_syntax = "virex"
