(function_declaration) @local.scope
(block) @local.scope
(for_statement) @local.scope

(parameter name: (identifier) @local.definition)
(var_declaration name: (identifier) @local.definition)
(let_declaration name: (identifier) @local.definition)
(function_declaration name: (identifier) @local.definition)

(identifier) @local.reference
