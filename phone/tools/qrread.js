import decodeQR from 'qr/decode.js';
self.qrRead=im=>{try{return decodeQR(im)}catch{return ''}};
