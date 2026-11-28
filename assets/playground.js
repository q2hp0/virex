(function () {
    const source = document.getElementById('play-source');
    const mode = document.getElementById('play-mode');
    const button = document.getElementById('play-run');
    const status = document.getElementById('play-status');
    const out = document.getElementById('play-out');
    const err = document.getElementById('play-err');
    const meta = document.getElementById('play-meta');
    if (!source || !mode || !button) return;

    const samples = {
        run: 'fn main() {\n    let name = "virex";\n    println("hello ${name}");\n}\n',
        interpret: 'fn main() {\n    let name = "virex";\n    println("hello ${name}");\n}\n',
        check: 'fn main() {\n    let x = 1;\n    if (x > 0) { println(x); }\n}\n',
        disasm: 'fn main() {\n    let a = 2;\n    let b = 3;\n    println(a + b);\n}\n',
        analyze: 'fn add(a, b) { return a + b; }\nfn main() { println(add(2, 3)); }\n',
        emit: 'fn main() {\n    println("module");\n}\n'
    };

    mode.addEventListener('change', function () {
        if (samples[mode.value]) source.value = samples[mode.value];
    });

    function show(text) {
        status.textContent = text;
    }

    async function run() {
        button.disabled = true;
        show('compiling…');
        out.textContent = '';
        err.textContent = '';
        meta.textContent = '';
        try {
            const response = await fetch('/api/compile', {
                method: 'POST',
                headers: {'Content-Type': 'application/json'},
                body: JSON.stringify({source: source.value, mode: mode.value})
            });
            if (!response.ok) {
                throw new Error('http ' + response.status);
            }
            const result = await response.json();
            out.textContent = result.stdout || '(no stdout)';
            err.textContent = result.stderr || '(no stderr)';
            meta.textContent = (result.command || '') + '\n' +
                'exit ' + result.code + ' · ' + result.duration_ms + ' ms';
            show(result.ok ? 'done' : 'failed');
        } catch (error) {
            err.textContent = String(error);
            show('local server not reachable. start it with: ' +
                 'python3 tools/site_server.py --port 8000');
        } finally {
            button.disabled = false;
        }
    }

    button.addEventListener('click', run);
    source.addEventListener('keydown', function (event) {
        if ((event.ctrlKey || event.metaKey) && event.key === 'Enter') {
            event.preventDefault();
            run();
        }
    });
}());
