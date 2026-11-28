(function (root) {
    'use strict';

    const source = document.getElementById('play-source');
    const mode = document.getElementById('play-mode');
    const button = document.getElementById('play-run');
    const status = document.getElementById('play-status');
    const out = document.getElementById('play-out');
    const err = document.getElementById('play-err');
    const meta = document.getElementById('play-meta');
    if (!source || !mode || !button) return;

    const samples = root.VirexExamples || {};
    if (samples[mode.value]) source.value = samples[mode.value];

    mode.addEventListener('change', function () {
        if (samples[mode.value]) source.value = samples[mode.value];
    });

    function show(text) {
        status.textContent = text;
    }

    function display(result, engine) {
        out.textContent = result.stdout || '(no stdout)';
        err.textContent = result.stderr || '(no stderr)';
        const command = result.command || engine;
        meta.textContent = engine + '\n' + command + '\n' +
            'exit ' + result.code + ' · ' + result.duration_ms + ' ms';
        show(result.ok ? 'done · ' + engine : 'failed · ' + engine);
    }

    async function localCompile(text, selectedMode) {
        const controller = new AbortController();
        const timer = setTimeout(function () { controller.abort(); }, 4000);
        try {
            const response = await fetch('/api/compile', {
                method: 'POST',
                signal: controller.signal,
                headers: {'Content-Type': 'application/json'},
                body: JSON.stringify({source: text, mode: selectedMode})
            });
            // static hosts return their 404 page here; that is the signal to
            // switch to the browser engine instead of showing an error.
            if (response.status === 404 || response.status === 405) return null;
            const type = response.headers.get('content-type') || '';
            if (type.indexOf('application/json') < 0) return null;
            return await response.json();
        } catch (error) {
            return null;
        } finally {
            clearTimeout(timer);
        }
    }

    async function run() {
        button.disabled = true;
        show('compiling…');
        out.textContent = '';
        err.textContent = '';
        meta.textContent = '';
        const text = source.value;
        const selectedMode = mode.value;
        try {
            const local = await localCompile(text, selectedMode);
            if (local) {
                display(local, 'local build/virex');
            } else if (root.VirexBrowser) {
                display(root.VirexBrowser.run(text, selectedMode), 'browser subset');
            } else {
                err.textContent = 'no compiler available on this host';
                show('failed');
            }
        } catch (error) {
            err.textContent = String(error);
            show('failed');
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
}(typeof globalThis !== 'undefined' ? globalThis : window));
