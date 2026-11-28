// a small, self-contained interpreter for a documented subset of virex.
// it exists so the playground works on static hosting (github pages), where
// there is no /api/compile. it is not the c++ compiler and never pretends to
// emit a real .vxc module; see docs.html#playground for the exact boundary.
(function (root) {
    'use strict';

    function VxError(message, line) {
        const error = new Error(line ? 'line ' + line + ': ' + message : message);
        error.name = 'VirexError';
        error.line = line || 0;
        return error;
    }

    function tokenize(source) {
        const tokens = [];
        let i = 0;
        let line = 1;
        const operators = [
            '??=', '||=', '&&=', '++', '--', '+=', '-=', '*=', '/=', '%=',
            '==', '!=', '<=', '>=', '&&', '||', '??', '..',
            '+', '-', '*', '/', '%', '=', '<', '>', '!', '?',
            '(', ')', '{', '}', '[', ']', ';', ',', '.', ':', '&', '|'
        ];

        function readString() {
            const startLine = line;
            i++; // opening quote
            const parts = [];
            let text = '';
            while (i < source.length) {
                const c = source[i];
                if (c === '"') {
                    i++;
                    if (text) parts.push({kind: 'text', value: text});
                    return {t: 'str', parts, line: startLine};
                }
                if (c === '\\') {
                    i++;
                    const e = source[i++];
                    if (e === 'n') text += '\n';
                    else if (e === 't') text += '\t';
                    else if (e === 'r') text += '\r';
                    else if (e === '$') text += '$';
                    else if (e === '"') text += '"';
                    else if (e === '\\') text += '\\';
                    else text += String(e === undefined ? '' : e);
                    continue;
                }
                if (c === '$' && source[i + 1] === '{') {
                    if (text) { parts.push({kind: 'text', value: text}); text = ''; }
                    i += 2;
                    let depth = 1;
                    let expr = '';
                    while (i < source.length && depth > 0) {
                        const d = source[i];
                        if (d === '{') depth++;
                        else if (d === '}') { depth--; if (depth === 0) { i++; break; } }
                        expr += d;
                        i++;
                    }
                    if (depth !== 0) throw VxError('unterminated interpolation', startLine);
                    parts.push({kind: 'expr', value: expr});
                    continue;
                }
                if (c === '\n') line++;
                text += c;
                i++;
            }
            throw VxError('unterminated string', startLine);
        }

        while (i < source.length) {
            const c = source[i];
            if (c === '\n') { line++; i++; continue; }
            if (/\s/.test(c)) { i++; continue; }
            if (c === '#' || (c === '/' && source[i + 1] === '/')) {
                while (i < source.length && source[i] !== '\n') i++;
                continue;
            }
            if (c === '/' && source[i + 1] === '*') {
                i += 2;
                while (i < source.length && !(source[i] === '*' && source[i + 1] === '/')) {
                    if (source[i] === '\n') line++;
                    i++;
                }
                if (i >= source.length) throw VxError('unterminated block comment', line);
                i += 2;
                continue;
            }
            if (c === '"') { tokens.push(readString()); continue; }
            if (/[0-9]/.test(c) || (c === '.' && /[0-9]/.test(source[i + 1] || ''))) {
                const startLine = line;
                let raw = '';
                while (i < source.length && /[0-9._]/.test(source[i])) raw += source[i++];
                tokens.push({t: 'num', v: Number(raw.replace(/_/g, '')), line: startLine});
                continue;
            }
            if (/[A-Za-z_]/.test(c)) {
                const startLine = line;
                let name = '';
                while (i < source.length && /[A-Za-z0-9_]/.test(source[i])) name += source[i++];
                tokens.push({t: 'id', v: name, line: startLine});
                continue;
            }
            const startLine = line;
            const op = operators.find(function (candidate) {
                return source.substr(i, candidate.length) === candidate;
            });
            if (!op) throw VxError('unexpected character ' + JSON.stringify(c), startLine);
            tokens.push({t: 'op', v: op, line: startLine});
            i += op.length;
        }
        tokens.push({t: 'eof', v: '<eof>', line: line});
        return tokens;
    }

    const BINARY = {
        '=': 1, '+=': 1, '-=': 1, '*=': 1, '/=': 1, '%=': 1,
        '??=': 1, '||=': 1, '&&=': 1,
        '?': 2, '??': 3, '||': 4, '&&': 5,
        '==': 6, '!=': 6,
        '<': 7, '<=': 7, '>': 7, '>=': 7, 'in': 7, '..': 7,
        '+': 8, '-': 8,
        '*': 9, '/': 9, '%': 9
    };

    class Parser {
        constructor(tokens) {
            this.tokens = tokens;
            this.i = 0;
        }
        peek(offset) { return this.tokens[this.i + (offset || 0)]; }
        is(value) { return this.peek().v === value; }
        take() { return this.tokens[this.i++]; }
        accept(value) {
            if (this.is(value)) { this.i++; return true; }
            return false;
        }
        expect(value) {
            if (!this.accept(value)) {
                throw VxError('expected ' + value + ', got ' + this.peek().v, this.peek().line);
            }
        }
        expectName(what) {
            const token = this.peek();
            if (token.t !== 'id') throw VxError('expected ' + what + ', got ' + token.v, token.line);
            this.i++;
            return token.v;
        }
        skipType(stop) {
            let depth = 0;
            while (this.peek().t !== 'eof') {
                const v = this.peek().v;
                if (depth === 0 && stop.indexOf(v) >= 0) return;
                if (v === '<' || v === '[' || v === '{' || v === '(') depth++;
                if (v === '>' || v === ']' || v === '}' || v === ')') depth--;
                this.i++;
            }
        }
        skipSemicolon() {
            if (!this.accept(';') && !this.is('}') && this.peek().t !== 'eof') {
                throw VxError('expected ;, got ' + this.peek().v, this.peek().line);
            }
        }
        parseProgram() {
            const body = [];
            while (this.peek().t !== 'eof') body.push(this.parseStatement());
            return {k: 'program', body};
        }
        parseBlock() {
            this.expect('{');
            const body = [];
            while (!this.is('}')) {
                if (this.peek().t === 'eof') throw VxError('unterminated block', this.peek().line);
                body.push(this.parseStatement());
            }
            this.expect('}');
            return {k: 'block', body};
        }
        parseFn() {
            this.expect('fn');
            let name = this.expectName('function name');
            if (this.accept('.')) name += '.' + this.expectName('method name');
            this.expect('(');
            const params = [];
            while (!this.is(')')) {
                const pname = this.expectName('parameter name');
                if (this.accept(':')) this.skipType([',', ')']);
                params.push(pname);
                if (!this.accept(',')) break;
            }
            this.expect(')');
            if (this.accept(':')) this.skipType(['{']);
            const line = this.peek().line;
            const body = this.parseBlock();
            return {k: 'fn', name, params, body, line};
        }
        parseLet() {
            const keyword = this.take().v;
            const name = this.expectName('variable name');
            if (this.accept(':')) this.skipType(['=', ';']);
            let init = null;
            if (this.accept('=')) init = this.parseExpression();
            this.skipSemicolon();
            return {k: 'let', name, init, mutable: keyword === 'var'};
        }
        parseStatement() {
            if (this.is('{')) return this.parseBlock();
            if (this.is('fn')) return this.parseFn();
            if (this.is('type')) {
                this.take();
                const name = this.expectName('type name');
                this.expect('{');
                const fields = [];
                while (!this.is('}')) {
                    const field = this.expectName('field name');
                    if (this.accept(':')) this.skipType([',', '}']);
                    fields.push(field);
                    if (!this.accept(',')) break;
                }
                this.expect('}');
                this.accept(';');
                return {k: 'type', name, fields};
            }
            if (this.is('let') || this.is('var')) return this.parseLet();
            if (this.is('return')) {
                const line = this.take().line;
                const value = this.is(';') || this.is('}') ? null : this.parseExpression();
                this.skipSemicolon();
                return {k: 'return', value, line};
            }
            if (this.is('break') || this.is('continue')) {
                const kind = this.take().v;
                this.skipSemicolon();
                return {k: kind};
            }
            if (this.is('if')) {
                this.take();
                this.expect('(');
                const cond = this.parseExpression();
                this.expect(')');
                const then = this.parseBlock();
                let otherwise = null;
                if (this.accept('else')) {
                    otherwise = this.is('if') ? this.parseStatement() : this.parseBlock();
                }
                return {k: 'if', cond, then, otherwise};
            }
            if (this.is('while')) {
                this.take();
                this.expect('(');
                const cond = this.parseExpression();
                this.expect(')');
                return {k: 'while', cond, body: this.parseBlock()};
            }
            if (this.is('do')) {
                this.take();
                const body = this.parseBlock();
                this.expect('while');
                this.expect('(');
                const cond = this.parseExpression();
                this.expect(')');
                this.skipSemicolon();
                return {k: 'do', body, cond};
            }
            if (this.is('for')) {
                this.take();
                this.expect('(');
                // for (x in xs) and for (i, v in xs)
                if (this.peek().t === 'id' &&
                    (this.peek(1).v === 'in' ||
                     (this.peek(1).v === ',' && this.peek(3).v === 'in'))) {
                    const names = [this.expectName('loop variable')];
                    if (this.accept(',')) names.push(this.expectName('loop variable'));
                    this.expect('in');
                    const expr = this.parseExpression();
                    this.expect(')');
                    return {k: 'forin', names, expr, body: this.parseBlock()};
                }
                let init = null;
                if (!this.is(';')) {
                    init = this.is('let') || this.is('var')
                        ? this.parseLet()
                        : {k: 'expr', expr: this.parseExpression(), line: this.peek().line};
                    if (init.k !== 'let') this.expect(';');
                } else this.take();
                const cond = this.is(';') ? null : this.parseExpression();
                this.expect(';');
                const step = this.is(')') ? null : this.parseExpression();
                this.expect(')');
                return {k: 'for', init, cond, step, body: this.parseBlock()};
            }
            if (this.is('match')) {
                this.take();
                this.expect('(');
                const value = this.parseExpression();
                this.expect(')');
                this.expect('{');
                const cases = [];
                let fallback = null;
                while (!this.is('}')) {
                    if (this.accept('default')) {
                        this.expect(':');
                        fallback = this.parseBlock();
                        continue;
                    }
                    this.expect('case');
                    const values = [this.parseExpression()];
                    while (this.accept(',')) values.push(this.parseExpression());
                    this.expect(':');
                    cases.push({values, body: this.parseBlock()});
                }
                this.expect('}');
                return {k: 'match', value, cases, fallback};
            }
            // labels such as outer: for (...) are only syntax sugar here
            if (this.peek().t === 'id' && this.peek(1).v === ':') {
                this.i += 2;
                return this.parseStatement();
            }
            const line = this.peek().line;
            const expr = this.parseExpression();
            this.skipSemicolon();
            return {k: 'expr', expr, line};
        }
        parseExpression(min) {
            let left = this.parsePrefix();
            while (true) {
                const token = this.peek();
                if (token.t === 'op' && (token.v === '(' || token.v === '[' || token.v === '.' ||
                    token.v === '++' || token.v === '--') && (min || 0) <= 10) {
                    if (token.v === '(') {
                        this.take();
                        const args = [];
                        while (!this.is(')')) {
                            args.push(this.parseExpression());
                            if (!this.accept(',')) break;
                        }
                        this.expect(')');
                        left = {k: 'call', callee: left, args, line: token.line};
                        continue;
                    }
                    if (token.v === '[') {
                        this.take();
                        const index = this.parseExpression();
                        this.expect(']');
                        left = {k: 'index', obj: left, index, line: token.line};
                        continue;
                    }
                    if (token.v === '.') {
                        this.take();
                        left = {k: 'member', obj: left, name: this.expectName('field name')};
                        continue;
                    }
                    this.take();
                    left = {k: 'postfix', op: token.v, target: left, line: token.line};
                    continue;
                }
                let op = token.v;
                if (token.t === 'id' && op === 'in') op = 'in';
                const precedence = BINARY[op];
                if (precedence === undefined || precedence < (min || 0)) break;
                this.i++;
                if (op === '?') {
                    const yes = this.parseExpression();
                    this.expect(':');
                    const no = this.parseExpression(precedence);
                    left = {k: 'ternary', cond: left, yes, no, line: token.line};
                    continue;
                }
                const right = this.parseExpression(precedence + (precedence === 1 ? 0 : 1));
                left = precedence === 1
                    ? {k: 'assign', op, a: left, b: right, line: token.line}
                    : {k: 'bin', op, a: left, b: right, line: token.line};
            }
            return left;
        }
        parsePrefix() {
            const token = this.take();
            if (token.t === 'num') return {k: 'num', v: token.v, line: token.line};
            if (token.t === 'str') return {k: 'str', parts: token.parts, line: token.line};
            if (token.t === 'id') {
                if (token.v === 'true' || token.v === 'false') return {k: 'bool', v: token.v === 'true'};
                if (token.v === 'null') return {k: 'null'};
                return {k: 'id', name: token.v, line: token.line};
            }
            if (token.v === '(') {
                const expr = this.parseExpression();
                this.expect(')');
                return expr;
            }
            if (token.v === '[') {
                const items = [];
                while (!this.is(']')) {
                    items.push(this.parseExpression());
                    if (!this.accept(',')) break;
                }
                this.expect(']');
                return {k: 'list', items};
            }
            if (token.v === '{') {
                const items = [];
                while (!this.is('}')) {
                    const key = this.parseExpression();
                    this.expect(':');
                    items.push([key, this.parseExpression()]);
                    if (!this.accept(',')) break;
                }
                this.expect('}');
                return {k: 'map', items};
            }
            if (token.v === '!' || token.v === '-' || token.v === '+' ||
                token.v === '++' || token.v === '--') {
                return {k: 'un', op: token.v, a: this.parseExpression(10), line: token.line};
            }
            throw VxError('unexpected token ' + token.v, token.line);
        }
    }

    class Env {
        constructor(parent) { this.parent = parent; this.vars = new Map(); }
        has(name) { return this.vars.has(name) || (this.parent && this.parent.has(name)); }
        get(name) {
            if (this.vars.has(name)) return this.vars.get(name);
            if (this.parent) return this.parent.get(name);
            throw VxError('undefined variable ' + name);
        }
        define(name, value) { this.vars.set(name, value); return value; }
        assign(name, value) {
            if (this.vars.has(name)) { this.vars.set(name, value); return value; }
            if (this.parent) return this.parent.assign(name, value);
            throw VxError('undefined variable ' + name);
        }
    }

    function ReturnSignal(value) { this.value = value; }
    function BreakSignal() {}
    function ContinueSignal() {}

    function keyText(value) {
        if (value === null) return 'null';
        if (typeof value === 'string') return value;
        if (typeof value === 'number' || typeof value === 'boolean') return String(value);
        return JSON.stringify(value);
    }

    function formatValue(value, nested) {
        if (value === null) return 'null';
        if (typeof value === 'boolean') return value ? 'true' : 'false';
        if (typeof value === 'number') return String(value);
        if (typeof value === 'string') return nested ? JSON.stringify(value) : value;
        if (Array.isArray(value)) {
            return '[' + value.map(function (item) { return formatValue(item, true); }).join(', ') + ']';
        }
        if (value instanceof Map) {
            const body = [];
            value.forEach(function (v, k) {
                body.push(JSON.stringify(keyText(k)) + ': ' + formatValue(v, true));
            });
            return '{' + body.join(', ') + '}';
        }
        if (value && value.__record) {
            const fields = [];
            value.fields.forEach(function (v, k) {
                fields.push(k + ': ' + formatValue(v, true));
            });
            return value.type + '(' + fields.join(', ') + ')';
        }
        if (value && value.kind === 'fn') return '<fn ' + value.name + '>';
        return String(value);
    }

    function isInt(value) { return typeof value === 'number' && Number.isInteger(value); }
    function truthy(value) { return value !== null && value !== false; }

    function deepEqual(a, b) {
        if (a === b) return true;
        if (Array.isArray(a) && Array.isArray(b)) {
            return a.length === b.length && a.every(function (v, i) { return deepEqual(v, b[i]); });
        }
        if (a instanceof Map && b instanceof Map) {
            if (a.size !== b.size) return false;
            let equal = true;
            a.forEach(function (v, k) { if (!b.has(k) || !deepEqual(v, b.get(k))) equal = false; });
            return equal;
        }
        return false;
    }

    const BUILTINS = {};
    function builtin(name, arity, implementation) {
        BUILTINS[name] = {arity, implementation, kind: 'builtin', name};
    }

    builtin('print', -1, function (args, ctx) {
        ctx.stdout += args.map(function (v) { return formatValue(v, false); }).join(' ') + '\n';
        return null;
    });
    builtin('println', -1, function (args, ctx) {
        ctx.stdout += args.map(function (v) { return formatValue(v, false); }).join(' ') + '\n';
        return null;
    });
    builtin('format', -1, function (args, ctx) {
        let i = 1;
        return String(args[0]).replace(/\{\}/g, function () {
            return formatValue(args[i++], false);
        });
    });
    builtin('len', 1, function (a) {
        if (typeof a[0] === 'string' || Array.isArray(a[0])) return a[0].length;
        if (a[0] instanceof Map) return a[0].size;
        throw VxError('len expects a string, list or map');
    });
    builtin('push', 2, function (a) {
        if (!Array.isArray(a[0])) throw VxError('push expects a list');
        a[0].push(a[1]); return null;
    });
    builtin('pop', 1, function (a) {
        if (!Array.isArray(a[0]) || a[0].length === 0) throw VxError('pop expects a non-empty list');
        return a[0].pop();
    });
    builtin('insert', 3, function (a) {
        if (!Array.isArray(a[0])) throw VxError('insert expects a list');
        a[0].splice(a[1], 0, a[2]); return null;
    });
    builtin('remove', 2, function (a) {
        if (!Array.isArray(a[0])) throw VxError('remove expects a list');
        return a[0].splice(a[1], 1)[0] || null;
    });
    builtin('map', 0, function () { return new Map(); });
    builtin('get', 2, function (a) {
        if (!(a[0] instanceof Map)) throw VxError('get expects a map');
        return a[0].has(keyText(a[1])) ? a[0].get(keyText(a[1])) : null;
    });
    builtin('set', 3, function (a) {
        if (!(a[0] instanceof Map)) throw VxError('set expects a map');
        a[0].set(keyText(a[1]), a[2]); return null;
    });
    builtin('has', 2, function (a) {
        return a[0] instanceof Map && a[0].has(keyText(a[1]));
    });
    builtin('del', 2, function (a) {
        if (a[0] instanceof Map) a[0].delete(keyText(a[1])); return null;
    });
    builtin('maplen', 1, function (a) { return a[0] instanceof Map ? a[0].size : 0; });
    builtin('keys', 1, function (a) {
        if (!(a[0] instanceof Map)) throw VxError('keys expects a map');
        return Array.from(a[0].keys());
    });
    builtin('values', 1, function (a) {
        if (!(a[0] instanceof Map)) throw VxError('values expects a map');
        return Array.from(a[0].values());
    });
    builtin('clear', 1, function (a) { if (a[0] instanceof Map) a[0].clear(); return null; });
    builtin('getor', 3, function (a) {
        return a[0] instanceof Map && a[0].has(keyText(a[1])) ? a[0].get(keyText(a[1])) : a[2];
    });
    builtin('upper', 1, function (a) { return String(a[0]).toUpperCase(); });
    builtin('lower', 1, function (a) { return String(a[0]).toLowerCase(); });
    builtin('trim', 1, function (a) { return String(a[0]).trim(); });
    builtin('starts', 2, function (a) { return String(a[0]).startsWith(String(a[1])); });
    builtin('ends', 2, function (a) { return String(a[0]).endsWith(String(a[1])); });
    builtin('contains', 2, function (a) {
        if (typeof a[0] === 'string') return a[0].indexOf(String(a[1])) >= 0;
        if (Array.isArray(a[0])) return a[0].some(function (v) { return deepEqual(v, a[1]); });
        if (a[0] instanceof Map) return a[0].has(keyText(a[1]));
        return false;
    });
    builtin('replace', 3, function (a) {
        return String(a[0]).split(String(a[1])).join(String(a[2]));
    });
    builtin('repeat', 2, function (a) { return String(a[0]).repeat(Math.max(0, a[1] | 0)); });
    builtin('chr', 1, function (a) { return String.fromCharCode(a[0]); });
    builtin('ord', 1, function (a) { return String(a[0]).charCodeAt(0); });
    builtin('str', 1, function (a) { return formatValue(a[0], false); });
    builtin('int', 1, function (a) {
        const v = Number(a[0]);
        if (!Number.isFinite(v)) throw VxError('int expects a number or numeric string');
        return Math.trunc(v);
    });
    builtin('float', 1, function (a) { return Number(a[0]); });
    builtin('sqrt', 1, function (a) { return Math.sqrt(a[0]); });
    builtin('pow', 2, function (a) { return Math.pow(a[0], a[1]); });
    builtin('abs', 1, function (a) { return Math.abs(a[0]); });
    builtin('min', 2, function (a) { return Math.min(a[0], a[1]); });
    builtin('max', 2, function (a) { return Math.max(a[0], a[1]); });
    builtin('floor', 1, function (a) { return Math.floor(a[0]); });
    builtin('ceil', 1, function (a) { return Math.ceil(a[0]); });
    builtin('round', 1, function (a) { return Math.round(a[0]); });
    builtin('slice', 3, function (a) {
        if (typeof a[0] !== 'string' && !Array.isArray(a[0])) throw VxError('slice expects a string or list');
        return a[0].slice(a[1], a[2]);
    });
    builtin('find', 2, function (a) { return String(a[0]).indexOf(String(a[1])); });
    builtin('assert', 1, function (a) {
        if (!truthy(a[0])) throw VxError('assertion failed');
        return null;
    });
    builtin('range', -1, function (a) {
        let start = 0, end, step = 1;
        if (a.length === 1) end = a[0];
        else { start = a[0]; end = a[1]; if (a.length > 2) step = a[2]; }
        if (step === 0) throw VxError('range step cannot be zero');
        const out = [];
        if (step > 0) for (let v = start; v < end; v += step) out.push(v);
        else for (let v = start; v > end; v += step) out.push(v);
        return out;
    });
    builtin('sum', 1, function (a) {
        if (!Array.isArray(a[0])) throw VxError('sum expects a list');
        return a[0].reduce(function (x, y) { return x + y; }, 0);
    });
    builtin('concat', 2, function (a) { return a[0].concat(a[1]); });
    builtin('extend', 2, function (a) { Array.prototype.push.apply(a[0], a[1]); return null; });
    builtin('unique', 1, function (a) {
        const out = [];
        a[0].forEach(function (v) { if (!out.some(function (x) { return deepEqual(x, v); })) out.push(v); });
        return out;
    });
    builtin('flatten', 1, function (a) {
        const out = [];
        a[0].forEach(function (v) { if (Array.isArray(v)) out.push.apply(out, v); else out.push(v); });
        return out;
    });
    builtin('zip', 2, function (a) {
        const out = [];
        for (let i = 0; i < Math.min(a[0].length, a[1].length); i++) out.push([a[0][i], a[1][i]]);
        return out;
    });
    builtin('deep_equal', 2, function (a) { return deepEqual(a[0], a[1]); });
    builtin('split', 2, function (a) { return String(a[0]).split(String(a[1])); });
    builtin('join', 2, function (a) {
        return a[0].map(function (v) { return formatValue(v, false); }).join(String(a[1]));
    });

    const METHODS = {
        string: {
            upper: ['upper'], lower: ['lower'], trim: ['trim'], starts: ['starts'],
            ends: ['ends'], contains: ['contains'], replace: ['replace'], repeat: ['repeat'],
            slice: ['slice'], find: ['find'], split: ['split'], len: ['len']
        },
        list: {
            push: ['push'], pop: ['pop'], insert: ['insert'], remove: ['remove'],
            contains: ['contains'], len: ['len'], slice: ['slice'],
            concat: ['concat'], extend: ['extend'], unique: ['unique'],
            flatten: ['flatten'], sum: ['sum']
        },
        map: {
            get: ['get'], set: ['set'], has: ['has'], del: ['del'],
            keys: ['keys'], values: ['values'], clear: ['clear'],
            getor: ['getor'], len: ['len'], contains: ['contains']
        }
    };

    function lvalue(node, env, ctx) {
        if (node.k === 'id') {
            return {get: function () { return env.get(node.name); },
                    set: function (v) { return env.assign(node.name, v); }};
        }
        if (node.k === 'member' && node.obj.k === 'id') {
            const record = env.get(node.obj.name);
            if (record && record.__record) {
                return {get: function () { return record.fields.get(node.name); },
                        set: function (v) { record.fields.set(node.name, v); return v; }};
            }
        }
        if (node.k === 'index') {
            const obj = evalExpr(node.obj, env, ctx);
            const index = evalExpr(node.index, env, ctx);
            if (Array.isArray(obj) && isInt(index)) {
                return {get: function () { return obj[index]; },
                        set: function (v) { obj[index] = v; return v; }};
            }
            if (obj instanceof Map) {
                const key = keyText(index);
                return {get: function () { return obj.has(key) ? obj.get(key) : null; },
                        set: function (v) { obj.set(key, v); return v; }};
            }
            throw VxError('index target is not assignable');
        }
        throw VxError('expression is not assignable');
    }

    function callFunction(callee, args, env, ctx) {
        if (callee && callee.kind === 'builtin') {
            if (callee.arity >= 0 && args.length !== callee.arity) {
                throw VxError(callee.name + ' expects ' + callee.arity + ' argument(s), got ' + args.length);
            }
            return callee.implementation(args, ctx);
        }
        if (callee && callee.kind === 'fn') {
            if (args.length !== callee.node.params.length) {
                throw VxError(callee.name + ' expects ' + callee.node.params.length +
                              ' argument(s), got ' + args.length);
            }
            const local = new Env(callee.env);
            callee.node.params.forEach(function (name, i) { local.define(name, args[i]); });
            try {
                execBlock(callee.node.body, local, ctx);
            } catch (signal) {
                if (signal instanceof ReturnSignal) return signal.value;
                throw signal;
            }
            return null;
        }
        throw VxError('value is not callable');
    }

    function evalExpr(node, env, ctx) {
        ctx.steps++;
        if (ctx.steps > 2000000) throw VxError('step limit reached');
        switch (node.k) {
            case 'num': case 'bool': return node.v;
            case 'null': return null;
            case 'str': {
                let out = '';
                node.parts.forEach(function (part) {
                    if (part.kind === 'text') { out += part.value; return; }
                    const tokens = tokenize(part.value);
                    const parser = new Parser(tokens);
                    const expr = parser.parseExpression();
                    out += formatValue(evalExpr(expr, env, ctx), false);
                });
                return out;
            }
            case 'id': return env.get(node.name);
            case 'list': return node.items.map(function (item) { return evalExpr(item, env, ctx); });
            case 'map': {
                const result = new Map();
                node.items.forEach(function (pair) {
                    result.set(keyText(evalExpr(pair[0], env, ctx)), evalExpr(pair[1], env, ctx));
                });
                return result;
            }
            case 'un': {
                if (node.op === '++' || node.op === '--') {
                    const slot = lvalue(node.a, env, ctx);
                    const value = slot.get();
                    slot.set(Number(value) + (node.op === '++' ? 1 : -1));
                    return value;
                }
                const value = evalExpr(node.a, env, ctx);
                if (node.op === '!') return !truthy(value);
                if (node.op === '-') return -value;
                return Number(value);
            }
            case 'postfix': {
                const slot = lvalue(node.target, env, ctx);
                const value = slot.get();
                slot.set(Number(value) + (node.op === '++' ? 1 : -1));
                return value;
            }
            case 'assign': {
                const slot = lvalue(node.a, env, ctx);
                if (node.op === '=') return slot.set(evalExpr(node.b, env, ctx));
                if (node.op === '??=') {
                    const current = slot.get();
                    return current === null ? slot.set(evalExpr(node.b, env, ctx)) : current;
                }
                if (node.op === '||=') {
                    const current = slot.get();
                    return truthy(current) ? current : slot.set(evalExpr(node.b, env, ctx));
                }
                if (node.op === '&&=') {
                    const current = slot.get();
                    return truthy(current) ? slot.set(evalExpr(node.b, env, ctx)) : current;
                }
                const current = slot.get();
                const right = evalExpr(node.b, env, ctx);
                const op = node.op.slice(0, -1);
                return slot.set(applyBinary(op, current, right));
            }
            case 'bin': {
                const op = node.op;
                if (op === '&&') return truthy(evalExpr(node.a, env, ctx)) ? evalExpr(node.b, env, ctx) : false;
                if (op === '||') return truthy(evalExpr(node.a, env, ctx)) ? true : evalExpr(node.b, env, ctx);
                if (op === '??') {
                    const left = evalExpr(node.a, env, ctx);
                    return left === null ? evalExpr(node.b, env, ctx) : left;
                }
                return applyBinary(op, evalExpr(node.a, env, ctx), evalExpr(node.b, env, ctx));
            }
            case 'ternary':
                return truthy(evalExpr(node.cond, env, ctx))
                    ? evalExpr(node.yes, env, ctx) : evalExpr(node.no, env, ctx);
            case 'index': {
                const obj = evalExpr(node.obj, env, ctx);
                const index = evalExpr(node.index, env, ctx);
                if (Array.isArray(obj) && isInt(index)) return obj[index] === undefined ? null : obj[index];
                if (typeof obj === 'string' && isInt(index)) return obj[index] === undefined ? null : obj[index];
                if (obj instanceof Map) return obj.has(keyText(index)) ? obj.get(keyText(index)) : null;
                throw VxError('index expects a list, string or map');
            }
            case 'member': {
                const obj = evalExpr(node.obj, env, ctx);
                if (obj && obj.__record && obj.fields.has(node.name)) return obj.fields.get(node.name);
                if (ctx.methods && ctx.methods[obj && obj.type + '.' + node.name]) {
                    return function () {
                        const args = Array.prototype.slice.call(arguments);
                        return callFunction(ctx.methods[obj.type + '.' + node.name],
                                            [obj].concat(args), env, ctx);
                    };
                }
                throw VxError('unknown field ' + node.name);
            }
            case 'call': {
                if (node.callee.k === 'member') {
                    const obj = evalExpr(node.callee.obj, env, ctx);
                    const args = node.args.map(function (arg) { return evalExpr(arg, env, ctx); });
                    if (obj && obj.__record && ctx.methods[obj.type + '.' + node.callee.name]) {
                        return callFunction(ctx.methods[obj.type + '.' + node.callee.name],
                                            [obj].concat(args), env, ctx);
                    }
                    const kind = Array.isArray(obj) ? 'list' : obj instanceof Map ? 'map'
                               : typeof obj === 'string' ? 'string' : null;
                    const method = kind && METHODS[kind][node.callee.name];
                    if (method) {
                        const fn = BUILTINS[method[0]];
                        return callFunction(fn, [obj].concat(args), env, ctx);
                    }
                    throw VxError('unknown method ' + node.callee.name);
                }
                const callee = evalExpr(node.callee, env, ctx);
                const args = node.args.map(function (arg) { return evalExpr(arg, env, ctx); });
                return callFunction(callee, args, env, ctx);
            }
            default:
                throw VxError('cannot evaluate node ' + node.k);
        }
    }

    function applyBinary(op, a, b) {
        switch (op) {
            case '+':
                if (typeof a === 'string' || typeof b === 'string') return formatValue(a, false) + formatValue(b, false);
                return a + b;
            case '-': return a - b;
            case '*': return a * b;
            case '/':
                if (b === 0) throw VxError('division by zero');
                return a / b;
            case '%':
                if (b === 0) throw VxError('division by zero');
                return a % b;
            case '==': return deepEqual(a, b);
            case '!=': return !deepEqual(a, b);
            case '<': return a < b;
            case '<=': return a <= b;
            case '>': return a > b;
            case '>=': return a >= b;
            case 'in':
                if (typeof a === 'string') return a.indexOf(String(b)) >= 0;
                if (Array.isArray(a)) return a.some(function (v) { return deepEqual(v, b); });
                if (a instanceof Map) return a.has(keyText(b));
                return false;
            case '..': {
                const out = [];
                for (let v = a; v < b; v++) out.push(v);
                return out;
            }
            default: throw VxError('unknown operator ' + op);
        }
    }

    function execStatement(node, env, ctx) {
        ctx.steps++;
        if (ctx.steps > 2000000) throw VxError('step limit reached');
        switch (node.k) {
            case 'block': execBlock(node, env, ctx); return;
            case 'fn': {
                const fn = {kind: 'fn', name: node.name, node, env, __define: true};
                if (node.name.indexOf('.') >= 0) {
                    ctx.methods[node.name] = fn;
                } else {
                    env.define(node.name, fn);
                }
                return;
            }
            case 'type':
                env.define(node.name, {
                    kind: 'builtin', name: node.name, arity: node.fields.length,
                    implementation: function (args) {
                        if (args.length !== node.fields.length) {
                            throw VxError(node.name + ' expects ' + node.fields.length + ' field(s)');
                        }
                        const fields = new Map();
                        node.fields.forEach(function (field, i) { fields.set(field, args[i]); });
                        return {__record: true, type: node.name, fields};
                    }
                });
                return;
            case 'let': env.define(node.name, node.init ? evalExpr(node.init, env, ctx) : null); return;
            case 'expr': evalExpr(node.expr, env, ctx); return;
            case 'return': throw new ReturnSignal(node.value ? evalExpr(node.value, env, ctx) : null);
            case 'break': throw new BreakSignal();
            case 'continue': throw new ContinueSignal();
            case 'if':
                if (truthy(evalExpr(node.cond, env, ctx))) execBlock(node.then, env, ctx);
                else if (node.otherwise) execStatement(node.otherwise, env, ctx);
                return;
            case 'while':
                while (truthy(evalExpr(node.cond, env, ctx))) {
                    try { execBlock(node.body, env, ctx); }
                    catch (signal) {
                        if (signal instanceof BreakSignal) break;
                        if (!(signal instanceof ContinueSignal)) throw signal;
                    }
                }
                return;
            case 'do':
                do {
                    try { execBlock(node.body, env, ctx); }
                    catch (signal) {
                        if (signal instanceof BreakSignal) break;
                        if (!(signal instanceof ContinueSignal)) throw signal;
                    }
                } while (truthy(evalExpr(node.cond, env, ctx)));
                return;
            case 'for':
                if (node.init) execStatement(node.init, env, ctx);
                while (!node.cond || truthy(evalExpr(node.cond, env, ctx))) {
                    try { execBlock(node.body, env, ctx); }
                    catch (signal) {
                        if (signal instanceof BreakSignal) break;
                        if (!(signal instanceof ContinueSignal)) throw signal;
                    }
                    if (node.step) evalExpr(node.step, env, ctx);
                }
                return;
            case 'forin': {
                const value = evalExpr(node.expr, env, ctx);
                const entries = [];
                if (Array.isArray(value)) {
                    value.forEach(function (v, i) { entries.push([i, v]); });
                } else if (typeof value === 'string') {
                    value.split('').forEach(function (v, i) { entries.push([i, v]); });
                } else if (value instanceof Map) {
                    value.forEach(function (v, k) { entries.push([k, v]); });
                }
                entries.forEach(function (entry) {
                    if (ctx.broke) return;
                    if (node.names.length === 1) env.define(node.names[0], entry[1]);
                    else { env.define(node.names[0], entry[0]); env.define(node.names[1], entry[1]); }
                    try { execBlock(node.body, env, ctx); }
                    catch (signal) {
                        if (signal instanceof BreakSignal) ctx.broke = true;
                        else if (!(signal instanceof ContinueSignal)) throw signal;
                    }
                });
                ctx.broke = false;
                return;
            }
            case 'match': {
                const value = evalExpr(node.value, env, ctx);
                let body = null;
                for (let i = 0; i < node.cases.length; i++) {
                    const values = node.cases[i].values.map(function (v) { return evalExpr(v, env, ctx); });
                    if (values.some(function (v) { return deepEqual(v, value); })) {
                        body = node.cases[i].body; break;
                    }
                }
                if (!body) body = node.fallback;
                if (body) execBlock(body, env, ctx);
                return;
            }
            default:
                throw VxError('cannot execute node ' + node.k);
        }
    }

    function execBlock(block, env, ctx) {
        for (let i = 0; i < block.body.length; i++) execStatement(block.body[i], env, ctx);
    }

    function countNodes(program) {
        const stats = {functions: 0, statements: 0, calls: 0, loops: 0, maxDepth: 0};
        function walkExpr(node, depth) {
            if (!node || typeof node !== 'object') return;
            stats.maxDepth = Math.max(stats.maxDepth, depth);
            if (node.k === 'call') stats.calls++;
            ['a', 'b', 'cond', 'value', 'index', 'obj', 'yes', 'no', 'expr'].forEach(function (key) {
                walkExpr(node[key], depth + 1);
            });
            if (node.args) node.args.forEach(function (arg) { walkExpr(arg, depth + 1); });
            if (node.items) node.items.forEach(function (item) {
                walkExpr(Array.isArray(item) ? item[1] : item, depth + 1);
            });
        }
        function walkBlock(block, depth) {
            if (!block) return;
            stats.maxDepth = Math.max(stats.maxDepth, depth);
            block.body.forEach(function (stmt) { walkStmt(stmt, depth + 1); });
        }
        function walkStmt(node, depth) {
            if (!node) return;
            stats.statements++;
            stats.maxDepth = Math.max(stats.maxDepth, depth);
            if (node.k === 'fn') stats.functions++;
            if (node.k === 'while' || node.k === 'for' || node.k === 'forin' || node.k === 'do') stats.loops++;
            walkExpr(node.expr, depth + 1);
            walkExpr(node.cond, depth + 1);
            walkExpr(node.value, depth + 1);
            walkBlock(node.body, depth + 1);
            walkBlock(node.then, depth + 1);
            walkBlock(node.otherwise && node.otherwise.k === 'block' ? node.otherwise : null, depth + 1);
            if (node.init) walkStmt(node.init, depth + 1);
            if (node.step) walkExpr(node.step, depth + 1);
        }
        program.body.forEach(function (stmt) { walkStmt(stmt, 0); });
        return stats;
    }

    function checkProgram(program) {
        const diagnostics = [];
        const declared = new Map();
        program.body.forEach(function (stmt) {
            if (stmt.k === 'fn') {
                if (declared.has(stmt.name)) {
                    diagnostics.push('line ' + stmt.line + ': duplicate function ' + stmt.name);
                }
                declared.set(stmt.name, stmt.params.length);
            }
        });
        function walkExpr(node) {
            if (!node || typeof node !== 'object') return;
            if (node.k === 'call' && node.callee.k === 'id') {
                const name = node.callee.name;
                if (!declared.has(name) && !BUILTINS[name] && name !== 'print' && name !== 'println') {
                    diagnostics.push('line ' + node.line + ': unknown function ' + name);
                } else if (declared.has(name) && declared.get(name) !== node.args.length) {
                    diagnostics.push('line ' + node.line + ': ' + name + ' expects ' +
                                     declared.get(name) + ' argument(s)');
                } else if (BUILTINS[name] && BUILTINS[name].arity >= 0 &&
                           BUILTINS[name].arity !== node.args.length) {
                    diagnostics.push('line ' + node.line + ': ' + name + ' expects ' +
                                     BUILTINS[name].arity + ' argument(s)');
                }
            }
            ['a', 'b', 'cond', 'value', 'index', 'obj', 'yes', 'no', 'expr'].forEach(function (key) {
                walkExpr(node[key]);
            });
            if (node.args) node.args.forEach(walkExpr);
        }
        function walkStmt(stmt) {
            if (!stmt) return;
            if (stmt.k === 'fn' && !declared.has(stmt.name)) declared.set(stmt.name, stmt.params.length);
            walkExpr(stmt.expr);
            walkExpr(stmt.cond);
            walkExpr(stmt.value);
            walkBlock(stmt.body);
            walkBlock(stmt.then);
            if (stmt.otherwise && stmt.otherwise.k === 'block') walkBlock(stmt.otherwise);
        }
        function walkBlock(block) {
            if (!block) return;
            block.body.forEach(walkStmt);
        }
        program.body.forEach(walkStmt);
        return diagnostics;
    }

    function listing(program) {
        let pc = 0;
        const lines = ['; browser instruction preview — not real virex bytecode'];
        function emit(text) { lines.push(String(pc++).padStart(4, '0') + ' ' + text); }
        function expr(node) {
            if (!node) return;
            switch (node.k) {
                case 'num': emit('load_const ' + node.v); return;
                case 'str': emit('load_const ' + JSON.stringify(node.parts.map(function (p) {
                    return p.kind === 'text' ? p.value : '${' + p.value + '}';
                }).join(''))); return;
                case 'id': emit('load_local ' + node.name); return;
                case 'bin': expr(node.a); expr(node.b); emit('binary ' + node.op); return;
                case 'un': expr(node.a); emit('unary ' + node.op); return;
                case 'assign': expr(node.b); emit('store ' + node.op); return;
                case 'call': node.args.forEach(expr); expr(node.callee); emit('call ' + node.args.length); return;
                case 'index': expr(node.obj); expr(node.index); emit('load_index'); return;
                case 'member': expr(node.obj); emit('load_field ' + node.name); return;
                case 'list': node.items.forEach(expr); emit('make_list ' + node.items.length); return;
                case 'map': node.items.forEach(function (p) { expr(p[0]); expr(p[1]); });
                    emit('make_map ' + node.items.length); return;
                case 'ternary': expr(node.cond); emit('jump_false'); expr(node.yes);
                    emit('jump'); expr(node.no); return;
                default: emit('node ' + node.k);
            }
        }
        function block(node) {
            if (!node) return;
            node.body.forEach(stmt);
        }
        function stmt(node) {
            if (!node) return;
            if (node.k === 'fn') { emit('fn ' + node.name + ' ' + node.params.length); block(node.body); emit('ret_null'); return; }
            if (node.k === 'type') { emit('type ' + node.name); return; }
            if (node.k === 'let') { expr(node.init); emit('store_local ' + node.name); return; }
            if (node.k === 'return') { expr(node.value); emit('return'); return; }
            if (node.k === 'if') { expr(node.cond); emit('jump_false'); block(node.then); emit('jump'); block(node.otherwise); return; }
            if (node.k === 'while') { emit('loop_start cond=' + (node.cond ? node.cond.k : 'true')); block(node.body); emit('loop_end'); return; }
            if (node.k === 'for' || node.k === 'forin') { emit('loop_start'); block(node.body); emit('loop_end'); return; }
            if (node.k === 'expr') { expr(node.expr); emit('pop'); return; }
            emit('stmt ' + node.k);
        }
        program.body.forEach(stmt);
        return lines.join('\n');
    }

    function modulePreview(program, source) {
        const names = [];
        program.body.forEach(function (stmt) { if (stmt.k === 'fn') names.push(stmt.name); });
        const body = [
            '; browser module preview — not a .vxc file',
            'source bytes: ' + source.length,
            'functions: ' + names.length,
            names.map(function (name) { return 'fn ' + name; }).join('\n'),
            'entry: ' + (names.indexOf('main') >= 0 ? 'main' : 'none')
        ].join('\n');
        let hash = 2166136261;
        for (let i = 0; i < body.length; i++) {
            hash ^= body.charCodeAt(i);
            hash = Math.imul(hash, 16777619);
        }
        return body + '\npreview hash (fnv1a): ' + (hash >>> 0).toString(16).padStart(8, '0');
    }

    function run(source, mode) {
        const started = Date.now();
        try {
            const tokens = tokenize(source);
            const program = new Parser(tokens).parseProgram();
            const stats = countNodes(program);
            let stdout = '';
            if (mode === 'check') {
                const diagnostics = checkProgram(program);
                stdout = 'browser subset check: ' + stats.functions + ' function(s), ' +
                         stats.statements + ' statement(s), ' + diagnostics.length + ' issue(s)\n' +
                         (diagnostics.length ? diagnostics.join('\n') : 'no issues found');
                return {ok: diagnostics.length === 0, stdout: stdout, stderr: '', code: 0,
                        command: 'browser subset check', duration_ms: Date.now() - started};
            }
            if (mode === 'analyze') {
                stdout = [
                    'browser subset analysis',
                    'functions: ' + stats.functions,
                    'statements: ' + stats.statements,
                    'calls: ' + stats.calls,
                    'loops: ' + stats.loops,
                    'max expression depth: ' + stats.maxDepth,
                    'functions: ' + program.body.filter(function (n) { return n.k === 'fn'; })
                        .map(function (n) { return n.name + '/' + n.params.length; }).join(', ')
                ].join('\n');
                return {ok: true, stdout: stdout, stderr: '', code: 0,
                        command: 'browser subset analyze', duration_ms: Date.now() - started};
            }
            if (mode === 'disasm') {
                return {ok: true, stdout: listing(program), stderr: '', code: 0,
                        command: 'browser instruction preview', duration_ms: Date.now() - started};
            }
            if (mode === 'emit') {
                return {ok: true, stdout: modulePreview(program, source), stderr: '', code: 0,
                        command: 'browser module preview', duration_ms: Date.now() - started};
            }
            if (mode !== 'run' && mode !== 'interpret') {
                throw VxError('unknown mode ' + mode);
            }
            const env = new Env(null);
            const ctx = {stdout: '', steps: 0, methods: {}, broke: false};
            Object.keys(BUILTINS).forEach(function (name) { env.define(name, BUILTINS[name]); });
            program.body.forEach(function (stmt) { execStatement(stmt, env, ctx); });
            if (!env.has('main')) throw VxError('no main function');
            const main = env.get('main');
            if (!main || main.kind !== 'fn') throw VxError('main is not a function');
            callFunction(main, [], env, ctx);
            return {ok: true, stdout: ctx.stdout, stderr: '', code: 0,
                    command: 'browser subset ' + mode, duration_ms: Date.now() - started};
        } catch (error) {
            return {ok: false, stdout: '', stderr: error.message, code: 1,
                    command: 'browser subset ' + mode, duration_ms: Date.now() - started};
        }
    }

    root.VirexBrowser = {run: run, version: '1'};
}(typeof globalThis !== 'undefined' ? globalThis : window));
