"""Vetores de protocolo e criptografia independentes. Material sintetico."""
import hmac
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from pathlib import Path
k,p,w=(bytes(range(i,i+16)) for i in (0,16,32))
h=lambda a,b:hmac.digest(a,b,'sha256')
t=h(h(p+w,k),b'miwear-auth\x01')
def enc(key,plain):
    e=Cipher(algorithms.AES(key),modes.CTR(key)).encryptor()
    return '0102'+(e.update(bytes.fromhex(plain))+e.finalize()).hex()
vs={
    'request':enc(t[16:],'0802104e'),
    'state':enc(t[:16],'0802104e220b8203080800106418012000'),
    'reject':enc(t[:16],'0802104ea00603'),
    'other':enc(t[:16],'0804100132022001'),
    'unknown':enc(t[:16],'081710112a050a03616263'),
    'duplicate':enc(t[:16],'0802104e220782030408000801'),
    'truncated':enc(t[:16],'0802104e220b82030808001064180120'),
}
src=Path(__file__).with_name('teste_xiaomi.c').read_text()
for name,v in vs.items():
    assert v in src,name
    print(name,v)
print('OK - vetores V1.6A coincidem com teste em C')
