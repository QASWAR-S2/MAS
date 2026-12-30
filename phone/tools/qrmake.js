import encodeQR from 'qr';
self.qrMake=u=>encodeQR(u,'raw',{ecc:'medium',border:2});
