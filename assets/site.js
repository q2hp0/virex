(function () {
    const content = document.getElementById('docs-content');
    const toc = document.getElementById('docs-toc');
    const search = document.getElementById('docs-search');
    if (!content || !toc) return;

    const sections = Array.from(content.querySelectorAll('section[id]'));
    const links = [];

    for (const section of sections) {
        const heading = section.querySelector('h2');
        const title = heading ? heading.textContent.trim() : section.id;
        const link = document.createElement('a');
        link.href = '#' + section.id;
        link.textContent = title;
        link.dataset.text = title.toLowerCase() + ' ' +
                            section.textContent.toLowerCase().replace(/\s+/g, ' ');
        toc.appendChild(link);
        links.push(link);
    }

    if (search) {
        search.addEventListener('input', function () {
            const needle = search.value.trim().toLowerCase();
            for (let i = 0; i < links.length; i++) {
                const visible = needle === '' || links[i].dataset.text.includes(needle);
                links[i].classList.toggle('hidden', !visible);
            }
        });
        search.addEventListener('keydown', function (event) {
            if (event.key !== 'Enter') return;
            const first = links.find(function (link) {
                return !link.classList.contains('hidden');
            });
            if (first) {
                event.preventDefault();
                location.hash = first.getAttribute('href').slice(1);
            }
        });
    }

    function update_active() {
        let active = sections[0];
        for (const section of sections) {
            if (section.getBoundingClientRect().top <= 140) active = section;
            else break;
        }
        for (const link of links) {
            const match = link.getAttribute('href') === '#' + active.id;
            link.classList.toggle('active', match);
        }
    }

    window.addEventListener('scroll', update_active, { passive: true });
    window.addEventListener('hashchange', update_active);
    update_active();
}());
