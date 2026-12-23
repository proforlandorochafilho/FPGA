"""Vetores independentes, TODOS sinteticos, sem dados da pulseira."""
import hmac
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from pathlib import Path
k,p,w=(bytes(range(i,i+16)) for i in (0,16,32))
h=lambda a,b:hmac.digest(a,b,'sha256')
t=h(h(p+w,k),b'miwear-auth\x01')
def enc(key,plain):
    e=Cipher(algorithms.AES(key),modes.CTR(key)).encryptor()
    return '0102'+(e.update(bytes.fromhex(plain))+e.finalize()).hex()
vec={
    'start':enc(t[16:],'0808102d'),
    'stop':enc(t[16:],'0808102e'),
    'ack_start':enc(t[:16],'0808102da00600'),
    'ack_stop':enc(t[:16],'0808102ea00600'),
    'reject_start':enc(t[:16],'0808102da00603'),
    'stats':enc(t[:16:],'0808102f520dba020a08a91210b601204c3002'),
    'missing_heart':enc(t[:16:],'0808102f5205ba02020800'),
    'invalid_heart':enc(t[:16:],'0808102f5206ba020320ff01'),
    'duplicate':enc(t[:16:],'0808102f5207ba020408010802'),
    'truncated':enc(t[:16:],'0808102f520dba020a08a91210b601204c30'),
}
src=Path(__file__).with_name('teste_xiaomi.c').read_text()
for name,v in vec.items():
    print(name,v)
    # Vector matching is verified once incorporated into the C test.
    assert v in src, name
