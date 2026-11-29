(() => {
  const root = document.documentElement;
  const themeButton = document.getElementById('theme-toggle');
  const tocButton = document.getElementById('toc-toggle');
  const sidebar = document.getElementById('sidebar');
  const search = document.getElementById('handbook-search');
  const results = document.getElementById('search-results');
  const chapters = [...document.querySelectorAll('main .chapter')];
  const tocLinks = [...document.querySelectorAll('#table-of-contents a')];

  const savedTheme = (() => { try { return localStorage.getItem('handbook-theme'); } catch (_) { return null; } })();
  if (savedTheme === 'dark' || savedTheme === 'light') root.dataset.theme = savedTheme;
  themeButton?.addEventListener('click', () => {
    const next = root.dataset.theme === 'dark' ? 'light' : 'dark';
    root.dataset.theme = next;
    try { localStorage.setItem('handbook-theme', next); } catch (_) {}
  });

  tocButton?.addEventListener('click', () => {
    const open = sidebar.classList.toggle('open');
    tocButton.setAttribute('aria-expanded', String(open));
  });
  tocLinks.forEach(link => link.addEventListener('click', () => {
    sidebar.classList.remove('open');
    tocButton?.setAttribute('aria-expanded', 'false');
  }));

  const normalize = value => value.toLocaleLowerCase('vi').replace(/đ/g, 'd').normalize('NFD').replace(/[\u0300-\u036f]/g, '');
  const closeResults = () => { results.hidden = true; results.innerHTML = ''; };
  const runSearch = () => {
    const query = normalize(search.value.trim());
    if (!query) { closeResults(); return; }
    const matches = chapters.map(section => {
      const text = normalize(section.innerText + ' ' + (section.dataset.search || ''));
      return text.includes(query) ? section : null;
    }).filter(Boolean).slice(0, 12);
    results.innerHTML = '';
    if (!matches.length) {
      const empty = document.createElement('div'); empty.className = 'search-empty'; empty.textContent = 'Không tìm thấy nội dung phù hợp.'; results.append(empty);
    } else {
      matches.forEach(section => {
        const link = document.createElement('a'); link.href = '#' + section.id;
        const heading = section.querySelector('h2')?.textContent || section.id;
        const excerpt = section.querySelector('p')?.textContent?.slice(0, 130) || '';
        link.textContent = heading;
        const small = document.createElement('small'); small.textContent = excerpt;
        link.append(small); link.addEventListener('click', closeResults); results.append(link);
      });
    }
    results.hidden = false;
  };
  search?.addEventListener('input', runSearch);
  search?.addEventListener('keydown', event => { if (event.key === 'Escape') closeResults(); });
  document.addEventListener('keydown', event => {
    if (event.key === '/' && !['INPUT','TEXTAREA'].includes(document.activeElement?.tagName)) { event.preventDefault(); search?.focus(); }
    if (event.key === 'Escape') closeResults();
  });
  document.addEventListener('click', event => {
    if (!results.contains(event.target) && event.target !== search) closeResults();
  });

  if ('IntersectionObserver' in window) {
    const observer = new IntersectionObserver(entries => {
      entries.forEach(entry => {
        if (!entry.isIntersecting) return;
        tocLinks.forEach(link => link.classList.toggle('active', link.hash === '#' + entry.target.id));
      });
    }, { rootMargin: '-18% 0px -72% 0px' });
    chapters.forEach(section => observer.observe(section));
  }
})();