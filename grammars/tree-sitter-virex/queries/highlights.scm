; keywords
[
  "fn" "type" "interface" "var" "let" "import" "extern"
  "if" "else" "for" "while" "do" "match" "case" "default"
  "return" "break" "continue" "try" "catch" "throw" "defer"
  "in" "implements" "assert" "print"
] @keyword

(boolean) @boolean
(null) @constant.builtin
(number) @number
(string) @string
(interpolated_string) @string
(interpolation) @meta.interpolation
(escape_sequence) @string.escape
(comment) @comment

(function_declaration name: (identifier) @function)
(function_declaration name: (qualified_name name: (identifier) @function.method))
(extern_declaration name: (identifier) @function)
(type_declaration name: (identifier) @type)
(interface_declaration name: (identifier) @type)
(interface_method name: (identifier) @function.method)

(parameter name: (identifier) @variable.parameter)
(field_declaration name: (identifier) @property)
(var_declaration name: (identifier) @variable)
(let_declaration name: (identifier) @variable)

(type_annotation name: (identifier) @type)
(import_declaration path: (string) @string.special)

(call_expression function: (identifier) @function.call)
(call_expression function: (member_expression property: (identifier) @function.method.call))
(member_expression property: (identifier) @property)

[
  "+" "-" "*" "/" "%" "=" "+=" "-=" "*=" "/=" "%=" "++" "--"
  "==" "!=" "<" "<=" ">" ">=" "&&=" "||=" "&&" "||" "!" "&" "|" "^" "~" "<<" ">>"
  "<<=" ">>=" "&=" "|=" "^=" "?" ":"
] @operator

["(" ")" "{" "}" "[" "]"] @punctuation.bracket
["," ";" "."] @punctuation.delimiter
