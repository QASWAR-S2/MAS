# update-key.pub (made by make-key.cmd on the owner's PC) -> updkey.inc. No file: an empty key, and the update check is not in the build at all. The key used by the tests is refused.
import os,sys,base64,re
os.chdir(os.path.dirname(os.path.abspath(__file__)));k=''
if os.path.exists('update-key.pub'):
    k=[l.strip() for l in open('update-key.pub',encoding='utf8') if l.strip() and not l.startswith('#')];k=k[0] if len(k)==1 else sys.exit('update-key.pub: one line with the key is expected')
    b=base64.b64decode(k,validate=True)
    if len(b)!=64:sys.exit('update-key.pub: not a P-256 public key')
    p=2**256-2**224+2**192+2**96-1;x=int.from_bytes(b[:32],'big');y=int.from_bytes(b[32:],'big')
    if (y*y-(x**3-3*x+0x5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b))%p:sys.exit('update-key.pub: not a point of the curve')
    if k==re.search(r'"(.*)"',open('test/updkey-test.inc').read())[1]:sys.exit('update-key.pub is the TEST key. It must never be in a release')
t='// made by updkey.py\n#define UPD_PUB "%s"\n'%k
if not os.path.exists('updkey.inc') or open('updkey.inc').read()!=t:open('updkey.inc','w').write(t)
print('update key:','present' if k else 'NONE, the update check is left out of this build')
