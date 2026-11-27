module.exports = grammar({
  name: 'virex',

  extras: $ => [/\s/, $.comment],

  word: $ => $.identifier,

  rules: {
    source_file: $ => repeat($._top_level),

    comment: $ => token(choice(seq('//', /.*/), seq('#', /.*/))),

    _top_level: $ => choice(
      $.function_declaration,
      $.extern_declaration,
      $.type_declaration,
      $.interface_declaration,
      $.var_declaration,
      $.import_declaration,
      $._statement
    ),

    import_declaration: $ => seq('import', field('path', $.string), optional(';')),

    extern_declaration: $ => seq(
      'extern',
      'fn',
      field('name', $.identifier),
      field('parameters', $.parameter_list),
      optional(field('return_type', $.type_annotation)),
      ';'
    ),

    function_declaration: $ => seq(
      'fn',
      field('name', choice($.identifier, $.qualified_name)),
      field('parameters', $.parameter_list),
      optional(field('return_type', $.type_annotation)),
      field('body', $.block)
    ),

    qualified_name: $ => seq(field('owner', $.identifier), '.', field('name', $.identifier)),

    parameter_list: $ => seq('(', optional(commaSep($.parameter)), ')'),

    parameter: $ => seq(
      field('name', $.identifier),
      optional(field('type', $.type_annotation)),
      optional(seq('=', field('default', $._expression)))
    ),

    type_annotation: $ => seq(':', field('name', $.identifier), optional('?')),

    type_declaration: $ => seq(
      'type',
      field('name', $.identifier),
      optional(seq('implements', commaSep1($.identifier))),
      field('body', $.type_body),
      optional(';')
    ),

    type_body: $ => seq('{', optional(commaSep($.field_declaration)), '}'),

    field_declaration: $ => seq(
      field('name', $.identifier),
      optional(field('type', $.type_annotation))
    ),

    interface_declaration: $ => seq(
      'interface',
      field('name', $.identifier),
      field('body', $.interface_body)
    ),

    interface_body: $ => seq('{', repeat($.interface_method), '}'),

    interface_method: $ => seq(
      'fn',
      field('name', $.identifier),
      field('parameters', $.parameter_list),
      optional(field('return_type', $.type_annotation)),
      optional(';')
    ),

    var_declaration: $ => seq(
      'var',
      field('name', $.identifier),
      optional(field('type', $.type_annotation)),
      optional(seq('=', field('value', $._expression))),
      optional(';')
    ),

    let_declaration: $ => seq(
      'let',
      field('name', $.identifier),
      optional(field('type', $.type_annotation)),
      '=',
      field('value', $._expression),
      optional(';')
    ),

    block: $ => seq('{', repeat($._statement), '}'),

    _statement: $ => choice(
      $.let_declaration,
      $.var_declaration,
      $.function_declaration,
      $.return_statement,
      $.if_statement,
      $.for_statement,
      $.while_statement,
      $.do_while_statement,
      $.match_statement,
      $.defer_statement,
      $.break_statement,
      $.continue_statement,
      $.try_statement,
      $.throw_statement,
      $.assert_statement,
      $.print_statement,
      $.expression_statement,
      $.block,
      ';'
    ),

    return_statement: $ => seq('return', optional($._expression), optional(';')),
    break_statement: $ => seq('break', optional($.identifier), optional(';')),
    continue_statement: $ => seq('continue', optional($.identifier), optional(';')),
    throw_statement: $ => seq('throw', $._expression, optional(';')),
    defer_statement: $ => seq(
      'defer',
      field('call', $.call_expression),
      optional(';')
    ),
    assert_statement: $ => seq('assert', $._expression, optional(';')),
    print_statement: $ => seq('print', '(', optional(commaSep($._expression)), ')', optional(';')),

    expression_statement: $ => seq($._expression, optional(';')),

    if_statement: $ => seq(
      'if', '(', field('condition', $._expression), ')',
      field('consequence', $._statement),
      optional(seq('else', field('alternative', $._statement)))
    ),

    while_statement: $ => seq('while', '(', field('condition', $._expression), ')', field('body', $._statement)),

    do_while_statement: $ => seq(
      'do', field('body', $._statement), 'while', '(', field('condition', $._expression), ')', optional(';')
    ),

    for_statement: $ => seq('for', '(', choice($.for_in_clause, $.for_c_clause), ')', field('body', $._statement)),

    for_c_clause: $ => seq(
      optional(choice($.let_declaration, $.var_declaration, $.expression_statement, $._expression)),
      ';',
      optional(field('condition', $._expression)),
      ';',
      optional(field('update', $._expression))
    ),

    for_in_clause: $ => seq(
      choice(
        field('name', $.identifier),
        seq(field('key', $.identifier), ',', field('value', $.identifier))
      ),
      'in',
      field('collection', $._expression)
    ),

    match_expression: $ => seq(
      'match', '(', field('value', $._expression), ')', '{',
      repeat($.match_expression_case),
      field('default', $.match_expression_default),
      '}'
    ),

    match_expression_case: $ => seq('case', commaSep1($._expression), ':', field('body', $._expression), ';'),
    match_expression_default: $ => seq('default', ':', field('body', $._expression), ';'),

    match_statement: $ => seq(
      'match', '(', field('value', $._expression), ')', '{',
      repeat($.match_case),
      optional($.match_default),
      '}'
    ),

    match_case: $ => seq('case', commaSep1($._expression), ':', field('body', $._statement)),
    match_default: $ => seq('default', ':', field('body', $._statement)),

    try_statement: $ => seq(
      'try', field('body', $.block),
      'catch', '(', field('error', $.identifier), ')', field('handler', $.block)
    ),

    _expression: $ => choice(
      $.assignment_expression,
      $.coalesce_expression,
      $.ternary_expression,
      $.binary_expression,
      $.update_expression,
      $.unary_expression,
      $.call_expression,
      $.slice_expression,
      $.index_expression,
      $.member_expression,
      $.function_literal,
      $.match_expression,
      $.interpolated_string,
      $.array_literal,
      $.map_literal,
      $.group_expression,
      $.identifier,
      $.number,
      $.string,
      $.boolean,
      $.null
    ),

    assignment_expression: $ => prec.right(1, seq(
      field('left', choice($.identifier, $.member_expression, $.index_expression)),
      field('op', choice('=', '+=', '-=', '*=', '/=', '%=', '<<=', '>>=', '&=', '|=', '^=', '??=', '&&=', '||=')),
      field('right', $._expression)
    )),

    coalesce_expression: $ => prec.right(1, seq(
      field('left', $._expression), '??', field('right', $._expression)
    )),

    ternary_expression: $ => prec.right(2, seq(
      field('condition', $._expression), '?', field('consequence', $._expression), ':', field('alternative', $._expression)
    )),

    binary_expression: $ => choice(
      prec.left(10, seq($._expression, '||', $._expression)),
      prec.left(11, seq($._expression, '&&', $._expression)),
      prec.left(12, seq($._expression, '|', $._expression)),
      prec.left(13, seq($._expression, '^', $._expression)),
      prec.left(14, seq($._expression, '&', $._expression)),
      prec.left(15, seq($._expression, choice('==', '!='), $._expression)),
      prec.left(16, seq($._expression, choice('<', '<=', '>', '>='), $._expression)),
      prec.left(17, seq($._expression, choice('<<', '>>'), $._expression)),
      prec.left(17, seq($._expression, '..', $._expression)),
      prec.left(18, seq($._expression, choice('+', '-'), $._expression)),
      prec.left(19, seq($._expression, choice('*', '/', '%'), $._expression))
    ),

    update_expression: $ => choice(
      prec.right(21, seq(choice('++', '--'), field('argument', choice($.identifier, $.member_expression, $.index_expression)))),
      prec.left(21, seq(field('argument', choice($.identifier, $.member_expression, $.index_expression)), choice('++', '--')))
    ),

    unary_expression: $ => prec.right(20, seq(choice('-', '!', '~'), $._expression)),

    call_expression: $ => prec(21, seq(field('function', $._expression), field('arguments', $.argument_list))),
    argument_list: $ => seq('(', optional(commaSep($._expression)), ')'),

    index_expression: $ => prec(22, seq(field('object', $._expression), '[', field('index', $._expression), ']')),
    slice_expression: $ => prec(22, seq(
      field('object', $._expression),
      '[',
      optional(field('start', $._expression)),
      ':',
      optional(field('end', $._expression)),
      ']'
    )),
    member_expression: $ => prec(22, seq(field('object', $._expression), '.', field('property', $.identifier))),

    function_literal: $ => seq('fn', field('parameters', $.parameter_list), optional(field('return_type', $.type_annotation)), field('body', $.block)),

    array_literal: $ => seq('[', optional(commaSep($._expression)), ']'),
    map_literal: $ => seq('{', optional(commaSep($.map_pair)), '}'),
    map_pair: $ => seq(field('key', $._expression), ':', field('value', $._expression)),
    group_expression: $ => seq('(', $._expression, ')'),

    identifier: $ => /[A-Za-z_][A-Za-z0-9_]*/,
    number: $ => token(choice(
      /0[xX][0-9A-Fa-f]+/,
      /[0-9]+\.[0-9]+([eE][+-]?[0-9]+)?/,
      /[0-9]+[eE][+-]?[0-9]+/,
      /[0-9]+/
    )),
    string: $ => token(seq('"', repeat(choice(/[^"\\\n]/, /\\[nrt0\\"']/, /\\x[0-9A-Fa-f]{2}/, /\\./)), '"')),
    // an interpolated string is lexed as pieces around ${...} so the inside
    // can be a full expression instead of an opaque token
    interpolated_string: $ => seq(
      '"',
      repeat(choice(
        $.string_fragment,
        $.escape_sequence,
        '$',
        $.interpolation
      )),
      '"'
    ),
    string_fragment: $ => token.immediate(/[^"\\$]+/),
    escape_sequence: $ => token.immediate(seq('\\', choice(
      /[nrt0\\"'$]/, /x[0-9A-Fa-f]{2}/, /[^nrt0\\"']/
    ))),
    interpolation: $ => seq('${', field('value', $._expression), '}'),
    boolean: $ => choice('true', 'false'),
    null: $ => 'null',
  }
});

function commaSep(rule) { return optional(commaSep1(rule)); }
function commaSep1(rule) { return seq(rule, repeat(seq(',', rule)), optional(',')); }
