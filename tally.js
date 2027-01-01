// Counts the visits to vilaverde3d.com at GoatCounter: which page, which site one came from, how wide the screen is, and whether the
// model opened or stopped. There are no cookies, nothing is kept on the visitor's device, and nobody is recognised.
// Whoever opens the site with #toggle-goatcounter at the end of its address is left out from then on, or counted again.
(() => {
  if (location.hostname !== 'vilaverde3d.com' || window !== top || navigator.webdriver) return;
  const flag = to => { try { if (to !== undefined) to ? localStorage.setItem('skipgc', 't') : localStorage.removeItem('skipgc'); return localStorage.getItem('skipgc') === 't'; } catch (e) { return false; } };
  if (location.hash === '#toggle-goatcounter') {
    flag(!flag());
    history.replaceState(null, '', location.pathname + location.search);
    addEventListener('load', () => {
      const note = document.body.appendChild(document.createElement('p'));
      note.textContent = flag() ? 'Your visits from this browser are not counted any more.' : 'Your visits from this browser are counted again.';
      note.style.cssText = 'position:fixed;z-index:99;left:50%;top:18px;transform:translateX(-50%);margin:0;padding:12px 18px;background:#f6efe2;color:#2b2420;border:1px dashed #9a3b32;border-radius:8px;font:16px sans-serif';
      setTimeout(() => note.remove(), 8000);
    });
  }
  const told = {}, send = (what) => {
    if (flag()) return;
    const to = 'https://joelazevedo.goatcounter.com/count?' + new URLSearchParams({...what, s: screen.width, rnd: Math.random().toString(36).slice(2, 7)});
    if (!navigator.sendBeacon || !navigator.sendBeacon(to)) new Image().src = to;
  };
  window.tally = name => { if (!told[name]) told[name] = 1, send({p: name, t: name, e: true}); };   // once for each visit
  const own = document.querySelector('link[rel=canonical]'), from = document.referrer;
  // At a first visit the start page stays hidden and loads itself once more, see isolate.js: that is one visit, not two.
  const visit = () => document.documentElement.style.visibility === 'hidden' ? setTimeout(visit, 300) :
    send({p: own ? new URL(own.href).pathname : location.pathname, t: document.title, ...(from && new URL(from).host !== location.host && {r: from})});
  visit();
})();
