/* Opened from the iPhone's Home Screen, iOS gives a page that is shorter than the screen a view that ends one status bar early (WebKit 301108): a strip under the bottom bar.
   A document as tall as the screen gets the whole of it. The cap keeps the page from scrolling where there is nothing to add. */
if(navigator.standalone===true||matchMedia('(display-mode:standalone)').matches)document.documentElement.classList.add('stand_');
/* the colour of the icon, chosen before MAS is added to the Home Screen. The phone takes the icon while it is added and never looks again, so the page must name the right one from its first moment */
self.masIco=k=>{const n=!['black','ivory','ice'].includes(k),f=(r,h)=>{const e=document.querySelector('link[rel="'+r+'"]');if(e&&e.getAttribute('href')!=h)e.setAttribute('href',h)};f('apple-touch-icon',n?'icon-180.png':'ic/'+k+'-180.png');f('icon',n?'icon-192.png':'ic/'+k+'-192.png');f('manifest',n?'manifest.webmanifest':'ic/'+k+'.webmanifest')};
try{const k=JSON.parse(localStorage.getItem('mas-ico'));if(k)self.masIco(k)}catch{}
