// A browser lets a page use several threads only if its server states that the page keeps to itself. GitHub Pages cannot say so, so
// this small go-between adds the three lines to everything that the page gets. It keeps nothing and asks nobody else.
self.addEventListener('install',()=>self.skipWaiting());
self.addEventListener('activate',e=>e.waitUntil(self.clients.claim()));
self.addEventListener('fetch',e=>{
  const q=e.request;
  if(new URL(q.url).origin!==location.origin||q.cache==='only-if-cached'&&q.mode!=='same-origin')return;
  e.respondWith(fetch(q).then(r=>{
    if(!r.status)return r;
    const h=new Headers(r.headers);
    h.set('Cross-Origin-Opener-Policy','same-origin');h.set('Cross-Origin-Embedder-Policy','require-corp');h.set('Cross-Origin-Resource-Policy','same-origin');
    return new Response([204,304].includes(r.status)?null:r.body,{status:r.status,statusText:r.statusText,headers:h});
  }));
});
